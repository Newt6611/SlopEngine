#include "engine/serialization/slop_file.h"
#include "engine/serialization/animation_serializer.h"
#include "engine/serialization/particle_serializer.h"
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <simdjson.h>

#include <cmath>
#include <fstream>
#include <stdexcept>
#include <system_error>

namespace slop {
namespace {
using Builder = simdjson::builder::string_builder;

std::filesystem::path ReadRelativePath(std::string_view value, const std::string& key) {
    std::filesystem::path path{value};
    path = path.lexically_normal();
    if (path.empty() || path.has_root_path() || value.contains('\0') || *path.begin() == "..")
        throw std::runtime_error("Expected relative path for " + key);
    return path;
}

void ReadProjectScenes(simdjson::ondemand::object& data, ProjectDefinition& project) {
    auto scenes = data["scenes"];
    if (scenes.error() != simdjson::NO_SUCH_FIELD) {
        for (auto item : scenes.get_object().value()) {
            std::string name(item.unescaped_key().value());
            if (name.empty() || name.contains('\0'))
                throw std::runtime_error("Expected a nonempty scene name");
            auto path = ReadRelativePath(item.value().get_string().value(), name);
            if (path.extension() != ".slop")
                throw std::runtime_error("Expected a .slop scene for " + name);
            if (!project.Scenes.emplace(name, path).second)
                throw std::runtime_error("Duplicate scene name: " + name);
        }
    }
    auto startup = data["startup_scene"];
    if (startup.error() != simdjson::NO_SUCH_FIELD) {
        project.StartupScene = startup.get_string().value();
        if (!project.Scenes.contains(*project.StartupScene))
            throw std::runtime_error("Unknown startup scene: " + *project.StartupScene);
    }
}

void ReadWindow(simdjson::ondemand::object& data, WindowConfig& config) {
    auto field = data["window"];
    if (field.error() == simdjson::NO_SUCH_FIELD)
        return;

    auto window = field.get_object().value();
    if (auto title = window["title"]; title.error() != simdjson::NO_SUCH_FIELD)
        config.Title = title.get_string().value();
    auto dimension = [&](const char* key, int fallback) {
        auto field = window[key];
        if (field.error() == simdjson::NO_SUCH_FIELD)
            return fallback;
        auto size = field.get_int64().value();
        if (size <= 0 || !std::in_range<int>(size))
            throw std::runtime_error(std::string("Invalid window ") + key);
        return static_cast<int>(size);
    };
    config.Width = dimension("width", config.Width);
    config.Height = dimension("height", config.Height);
    if (auto resize = window["resizable"]; resize.error() != simdjson::NO_SUCH_FIELD)
        config.Resizable = resize.get_bool().value();
}

void Validate(const ParticleDefinition2D& p) {
    if (p.Name.empty() || !simdjson::validate_utf8(p.Name))
        throw std::runtime_error("Expected a nonempty UTF-8 particle name");
    if (p.Count < 0 || !std::isfinite(p.Duration) || p.Duration <= 0)
        throw std::runtime_error("Invalid particle count or duration");
    if (!(p.Angle >= 0 && p.Angle <= 360))
        throw std::runtime_error("Expected a circle angle from 0 to 360 degrees");
    if (!(p.MaxVelocity >= p.MinVelocity))
        throw std::runtime_error("Particle velocity range is reversed");
    for (float value : {p.MinVelocity, p.MaxVelocity, p.Drag, p.StartSize, p.EndSize})
        if (!std::isfinite(value) || value < 0)
            throw std::runtime_error("Expected finite nonnegative particle speed, drag and size");
    for (float value : {p.Gravity.x, p.Gravity.y, p.StartColor.r, p.StartColor.g, p.StartColor.b,
                        p.StartColor.a, p.EndColor.r, p.EndColor.g, p.EndColor.b, p.EndColor.a})
        if (!std::isfinite(value))
            throw std::runtime_error("Expected finite particle gravity and colors");
}

template <class Vec> Vec ReadVector(simdjson::ondemand::array array) {
    Vec result{};
    int i = 0;
    for (auto value : array) {
        if (i == result.length())
            throw std::runtime_error("Too many vector components");
        result[i++] = value.get_float().value();
    }
    if (i != result.length())
        throw std::runtime_error("Missing vector components");
    return result;
}

void WriteVector(Builder& out, const auto& vector) {
    out.start_array();
    for (int i = 0; i < vector.length(); ++i) {
        if (i)
            out.append_comma();
        out.append(vector[i]);
    }
    out.end_array();
}

// These strings are the on-disk format, independent of the underlying enum values.
constexpr std::pair<Interpolation, std::string_view> modes[] = {{Interpolation::STEP, "step"},
                                                                {Interpolation::LINEAR, "linear"}};
constexpr std::pair<Easing, std::string_view> curves[] = {{Easing::LINEAR, "linear"},
                                                          {Easing::IN_QUAD, "in_quad"},
                                                          {Easing::OUT_QUAD, "out_quad"},
                                                          {Easing::IN_OUT_QUAD, "in_out_quad"},
                                                          {Easing::IN_CUBIC, "in_cubic"},
                                                          {Easing::OUT_CUBIC, "out_cubic"},
                                                          {Easing::IN_OUT_CUBIC, "in_out_cubic"},
                                                          {Easing::IN_SINE, "in_sine"},
                                                          {Easing::OUT_SINE, "out_sine"},
                                                          {Easing::IN_OUT_SINE, "in_out_sine"},
                                                          {Easing::SMOOTHSTEP, "smoothstep"}};

auto ReadEnum(const auto& entries, std::string_view name) {
    for (auto [value, label] : entries)
        if (label == name)
            return value;
    throw std::runtime_error("Unknown animation setting: " + std::string(name));
}

std::string_view EnumName(const auto& entries, auto value) {
    for (auto [key, label] : entries)
        if (key == value)
            return label;
    throw std::runtime_error("Invalid animation setting");
}

template <class T> constexpr std::string_view TrackType() {
    if constexpr (std::is_same_v<T, float>)
        return "float";
    else if constexpr (std::is_same_v<T, glm::vec2>)
        return "vec2";
    else if constexpr (std::is_same_v<T, glm::vec3>)
        return "vec3";
    else if constexpr (std::is_same_v<T, glm::vec4>)
        return "vec4";
    else {
        static_assert(std::is_same_v<T, glm::quat>);
        return "quat";
    }
}

template <class T> void CheckValue(const T& value) {
    if constexpr (std::is_same_v<T, float>) {
        if (!std::isfinite(value))
            throw std::runtime_error("Expected a finite keyframe value");
    } else {
        for (int i = 0; i < value.length(); ++i)
            CheckValue(value[i]);
    }
}

template <class T> AnimationTrack<T> ReadTrack(simdjson::ondemand::object& track) {
    std::string path(track["path"].get_string().value());
    std::vector<Keyframe<T>> keys;
    for (auto entry : track["keys"].get_array()) {
        auto key = entry.get_object().value();
        const double time = key["time"].get_double().value();
        T value;
        if constexpr (std::is_same_v<T, float>)
            value = key["value"].get_float().value();
        else if constexpr (std::is_same_v<T, glm::quat>) {
            const auto q = ReadVector<glm::vec4>(key["value"].get_array().value());
            value = glm::quat(q.w, q.x, q.y, q.z);
        } else
            value = ReadVector<T>(key["value"].get_array().value());
        CheckValue(value);
        const auto mode = ReadEnum(modes, key["interpolation"].get_string().value());
        const auto curve = ReadEnum(curves, key["easing"].get_string().value());
        keys.push_back({time, value, mode, curve});
    }
    return AnimationTrack<T>(std::move(path), std::move(keys));
}

AnimationClip ReadAnimation(simdjson::ondemand::object& root) {
    std::vector<AnimationClip::Track> tracks;
    auto data = root["data"].get_object().value();
    for (auto entry : data["tracks"].get_array()) {
        auto track = entry.get_object().value();
        const auto type = track["type"].get_string().value();
        if (type == TrackType<float>())
            tracks.emplace_back(ReadTrack<float>(track));
        else if (type == TrackType<glm::vec2>())
            tracks.emplace_back(ReadTrack<glm::vec2>(track));
        else if (type == TrackType<glm::vec3>())
            tracks.emplace_back(ReadTrack<glm::vec3>(track));
        else if (type == TrackType<glm::vec4>())
            tracks.emplace_back(ReadTrack<glm::vec4>(track));
        else if (type == TrackType<glm::quat>())
            tracks.emplace_back(ReadTrack<glm::quat>(track));
        else
            throw std::runtime_error("Unknown animation track type: " + std::string(type));
    }
    return AnimationClip(std::move(tracks));
}

template <class T> void WriteTrack(Builder& out, const AnimationTrack<T>& track) {
    if (!simdjson::validate_utf8(track.GetPath()))
        throw std::runtime_error("Expected a UTF-8 animation track path");
    out.append_raw("\n    {");
    out.append_key_value("type", TrackType<T>());
    out.append_comma();
    out.append_key_value("path", track.GetPath());
    out.append_raw(R"(,"keys":[)");
    bool first = true;
    for (const auto& key : track.GetKeys()) {
        if (!first)
            out.append_comma();
        first = false;
        out.append_raw("\n      {");
        out.append_key_value("time", key.Time);
        out.append_raw(R"(,"value":)");
        const auto& v = key.Value;
        CheckValue(v);
        if constexpr (std::is_same_v<T, float>)
            out.append(v);
        else if constexpr (std::is_same_v<T, glm::quat>)
            WriteVector(out, glm::vec4{v.x, v.y, v.z, v.w});
        else
            WriteVector(out, v);
        out.append_comma();
        out.append_key_value("interpolation", EnumName(modes, key.Mode));
        out.append_comma();
        out.append_key_value("easing", EnumName(curves, key.Curve));
        out.end_object();
    }
    out.append_raw("\n    ]}");
}

ParticleDefinition2D ReadParticle(simdjson::ondemand::object& root) {
    ParticleDefinition2D p;
    p.Name = root["name"].get_string().value();
    auto data = root["data"].get_object().value();
    auto emission = data["emission"].get_object().value();
    p.Count = emission["count"].get_int32().value();
    p.Duration = emission["duration"].get_float().value();
    p.Loop = emission["loop"].get_bool().value();
    auto shape = data["shape"].get_object().value();
    if (shape["type"].get_string().value() != "circle")
        throw std::runtime_error("Unsupported particle shape");
    p.Angle = shape["angle"].get_float().value();
    auto velocity = data["velocity"].get_object().value();
    p.MinVelocity = velocity["min"].get_float().value();
    p.MaxVelocity = velocity["max"].get_float().value();
    p.Gravity = ReadVector<glm::vec2>(data["gravity"].get_array().value());
    p.Drag = data["drag"].get_float().value();
    auto size = data["size"].get_object().value();
    p.StartSize = size["start"].get_float().value();
    p.EndSize = size["end"].get_float().value();
    auto color = data["color"].get_object().value();
    p.StartColor = ReadVector<glm::vec4>(color["start"].get_array().value());
    p.EndColor = ReadVector<glm::vec4>(color["end"].get_array().value());
    Validate(p);
    return p;
}

SceneFields ReadFields(const SceneComponent& type, simdjson::ondemand::object object) {
    SceneFields fields;
    for (auto item : object) {
        const auto& field = type.Field(item.unescaped_key().value());
        auto value = std::visit(
            [&]<typename T>(T) -> SceneValue {
                if constexpr (std::is_same_v<T, float>)
                    return item.value().get_float().value();
                else if constexpr (std::is_same_v<T, int>) {
                    auto number = item.value().get_int64().value();
                    if (!std::in_range<int>(number))
                        throw std::runtime_error("Integer out of range: " + type.Name + "." + field.Name);
                    return static_cast<int>(number);
                } else if constexpr (std::is_same_v<T, bool>)
                    return item.value().get_bool().value();
                else if constexpr (std::is_same_v<T, std::string>)
                    return std::string(item.value().get_string().value());
                else
                    return ReadVector<T>(item.value().get_array().value());
            },
            field.Type);
        if (!fields.emplace(field.Name, value).second)
            throw std::runtime_error("Duplicate field: " + type.Name + "." + field.Name);
    }
    return fields;
}

void Validate(const SceneDefinition& scene, const SceneRegistry& types) {
    if (scene.Name.empty() || !simdjson::validate_utf8(scene.Name))
        throw std::runtime_error("Expected a scene name");
    std::unordered_map<std::string, std::string> parents;
    bool hasCamera = false;
    auto checkSize = [](glm::vec2 size) {
        if (!(size.x > 0 && size.y > 0 && std::isfinite(size.x) && std::isfinite(size.y)))
            throw std::runtime_error("Invalid 2D size");
    };
    for (const auto& node : scene.Entities) {
        if (node.Prefab && (node.Prefab->Name.empty() || node.Sprite || node.Camera ||
                            node.Emitter || !node.Components.empty()))
            throw std::runtime_error(
                "Prefab instances require a name and store their overrides inside prefab");
        for (const auto& [name, values] : node.Components) {
            const auto& type = FindSceneComponent(name, types);
            for (const auto& [key, value] : values) {
                bool finite = std::visit(
                    []<typename T>(T v) {
                        if constexpr (std::is_arithmetic_v<T>)
                            return bool(std::isfinite(v));
                        else if constexpr (std::is_same_v<T, std::string>)
                            return true;
                        else {
                            for (int i = 0; i < v.length(); ++i)
                                if (!std::isfinite(v[i]))
                                    return false;
                            return true;
                        }
                    },
                    value);
                if (!finite || type.Field(key).Type.index() != value.index())
                    throw std::runtime_error("Invalid field: " + name + "." + key);
            }
        }
        if (node.Camera) {
            if (hasCamera)
                throw std::runtime_error("Only one Camera2D is supported");
            hasCamera = true;
            checkSize(node.Camera->Size);
        }
        if (node.Sprite) {
            checkSize(node.Sprite->Size);
            if (!simdjson::validate_utf8(node.Sprite->TexturePath))
                throw std::runtime_error("Invalid texture path");
            for (int i = 0; i < 4; ++i)
                if (!std::isfinite(node.Sprite->Color[i]))
                    throw std::runtime_error("Invalid sprite color");
        }
        if (node.Id.empty() || !parents.emplace(node.Id, node.Parent).second)
            throw std::runtime_error("Missing or duplicate entity ID");
        if (!simdjson::validate_utf8(node.Name) || !simdjson::validate_utf8(node.Id))
            throw std::runtime_error("Invalid UTF-8 in scene entity");
        if (node.Emitter && node.Emitter->AssetPath.empty())
            Validate(node.Emitter->Particle);
        const auto& t = node.Local;
        for (int i = 0; i < 3; ++i)
            if (!std::isfinite(t.Position[i]) || !std::isfinite(t.Scale[i]))
                throw std::runtime_error("Invalid transform");
        const float norm = glm::length(t.Rotation);
        if (!std::isfinite(norm) || std::abs(norm - 1.f) > 0.001f)
            throw std::runtime_error("Expected a unit quaternion");
    }
    std::unordered_set<std::string> checked;
    for (const auto& node : scene.Entities) {
        std::unordered_set<std::string> chain;
        for (auto id = node.Id; !id.empty() && !checked.contains(id); id = parents.at(id)) {
            if (!parents.contains(id))
                throw std::runtime_error("Unknown parent: " + id);
            if (!chain.insert(id).second)
                throw std::runtime_error("Cycle in scene hierarchy");
        }
        checked.insert(chain.begin(), chain.end());
    }
}

PrefabOverrides ReadPrefab(simdjson::ondemand::object& root, const SceneRegistry& registry) {
    PrefabOverrides changes{std::string(root["name"].get_string().value()), {}};
    auto read_components = [&](simdjson::ondemand::object object, ComponentOverrides& components) {
        for (auto item : object) {
            const auto& component = FindSceneComponent(item.unescaped_key().value(), registry);
            auto [it, inserted] = components.try_emplace(component.Name);
            if (!inserted)
                throw std::runtime_error("Duplicate component: " + component.Name);
            if (!item.value().is_null().value())
                it->second = ReadFields(component, item.value().get_object().value());
        }
    };
    read_components(root["components"].get_object().value(), changes.Components);
    auto children = root["children"];
    if (children.error() != simdjson::NO_SUCH_FIELD) {
        for (auto child : children.get_object()) {
            auto [it, inserted] =
                changes.Children.try_emplace(std::string(child.unescaped_key().value()));
            if (!inserted)
                throw std::runtime_error("Duplicate prefab child: " + it->first);
            read_components(child.value().get_object().value(), it->second);
        }
    }
    return changes;
}

SceneDefinition ReadScene(simdjson::ondemand::object& root,
                          const std::filesystem::path& directory, const SceneRegistry& types) {
    SceneDefinition scene;
    scene.Name = root["name"].get_string().value();
    for (auto item : root["data"]["entities"].get_array()) {
        SceneNode node;
        auto object = item.get_object().value();
        node.Id = object["id"].get_string().value();
        node.Name = object["name"].get_string().value();
        auto visible = object["visible"];
        if (visible.error() != simdjson::NO_SUCH_FIELD)
            node.Visible = visible.get_bool().value();
        auto prefab = object["prefab"];
        if (prefab.error() != simdjson::NO_SUCH_FIELD) {
            auto data = prefab.get_object().value();
            node.Prefab = ReadPrefab(data, types);
        }
        auto parent = object["parent"];
        if (parent.error() != simdjson::NO_SUCH_FIELD)
            node.Parent = parent.get_string().value();
        for (auto component : object["components"].get_object()) {
            const auto key = component.unescaped_key().value();
            if (key == "Sprite2D") {
                if (node.Sprite)
                    throw std::runtime_error("Duplicate Sprite2D");
                auto data = component.value().get_object().value();
                auto& sprite = node.Sprite.emplace();
                sprite.TexturePath = data["texture"].get_string().value();
                sprite.Size = ReadVector<glm::vec2>(data["size"].get_array().value());
                sprite.Color = ReadVector<glm::vec4>(data["color"].get_array().value());
                continue;
            }
            if (key == "Camera2D") {
                if (node.Camera)
                    throw std::runtime_error("Duplicate Camera2D");
                auto data = component.value().get_object().value();
                node.Camera.emplace().Size =
                    ReadVector<glm::vec2>(data["size"].get_array().value());
                continue;
            }
            if (key == "ParticleEmitter2D") {
                if (node.Emitter)
                    throw std::runtime_error("Duplicate ParticleEmitter2D");
                auto emitter = component.value().get_object().value();
                auto asset = emitter["asset"];
                if (asset.error() == simdjson::NO_SUCH_FIELD) {
                    node.Emitter = ParticleEmitter2D{ReadParticle(emitter)};
                } else {
                    std::filesystem::path relative{asset.get_string().value()};
                    if (relative.empty() || relative.is_absolute() ||
                        relative.extension() != ".slop")
                        throw std::runtime_error("Expected a scene-relative particle .slop path");
                    if (emitter["data"].error() != simdjson::NO_SUCH_FIELD)
                        throw std::runtime_error("Cannot mix linked and inline particle settings");
                    node.Emitter.emplace().AssetPath = (directory / relative).lexically_normal();
                }
                continue;
            }
            if (key != "Transform") {
                const auto& type = FindSceneComponent(key, types);
                auto fields = ReadFields(type, component.value().get_object().value());
                if (!node.Components.emplace(type.Name, std::move(fields)).second)
                    throw std::runtime_error("Duplicate component: " + type.Name);
                continue;
            }
            auto transform = component.value().get_object().value();
            node.Local.Position = ReadVector<glm::vec3>(transform["position"].get_array().value());
            auto q = ReadVector<glm::vec4>(transform["rotation"].get_array().value());
            node.Local.Rotation = glm::quat{q.w, q.x, q.y, q.z};
            node.Local.Scale = ReadVector<glm::vec3>(transform["scale"].get_array().value());
        }
        scene.Entities.push_back(std::move(node));
    }
    Validate(scene, types);
    return scene;
}

void WriteParticleFields(Builder& out, const ParticleDefinition2D& p) {
    out.escape_and_append_with_quotes(p.Name);
    out.append_raw(",\n  \"data\": {\n    \"emission\": {");
    out.append_key_value("count", p.Count);
    out.append_comma();
    out.append_key_value("duration", p.Duration);
    out.append_comma();
    out.append_key_value("loop", p.Loop);
    out.append_raw("},\n    \"shape\": {\"type\":\"circle\",");
    out.append_key_value("angle", p.Angle);
    out.append_raw("},\n    \"velocity\": {");
    out.append_key_value("min", p.MinVelocity);
    out.append_comma();
    out.append_key_value("max", p.MaxVelocity);
    out.append_raw("},\n    \"gravity\": ");
    WriteVector(out, p.Gravity);
    out.append_raw(",\n    ");
    out.append_key_value("drag", p.Drag);
    out.append_raw(",\n    \"size\": {");
    out.append_key_value("start", p.StartSize);
    out.append_comma();
    out.append_key_value("end", p.EndSize);
    out.append_raw("},\n    \"color\": {\"start\":");
    WriteVector(out, p.StartColor);
    out.append_raw(",\"end\":");
    WriteVector(out, p.EndColor);
    out.append_raw("}\n  }");
}

void WriteFields(Builder& out, const SceneFields& fields) {
    out.append_raw(":{");
    bool firstField = true;
    for (const auto& [key, value] : fields) {
        if (!firstField)
            out.append_comma();
        firstField = false;
        out.escape_and_append_with_quotes(key);
        out.append_raw(":");
        std::visit(
            [&]<typename T>(T v) {
                if constexpr (std::is_arithmetic_v<T>)
                    out.append(v);
                else if constexpr (std::is_same_v<T, std::string>)
                    out.escape_and_append_with_quotes(v);
                else
                    WriteVector(out, v);
            },
            value);
    }
    out.append_raw("}");
}

void WriteFile(const std::filesystem::path& path, Builder& out) {
    // Only replace the previous asset after the complete document reaches disk.
    const auto json = out.view().value();
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream file(temporary, std::ios::binary | std::ios::noreplace);
    if (!file)
        throw std::runtime_error("Cannot create " + temporary.string());
    file << json;
    file.close();
    std::error_code error;
    if (file)
        std::filesystem::rename(temporary, path, error);
    if (!file || error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw std::runtime_error("Cannot save asset " + path.string());
    }
}

std::filesystem::path ReadPreviewSprite(simdjson::ondemand::object& root,
                                        const std::filesystem::path& path) {
    auto editor = root["editor"];
    if (editor.error() == simdjson::NO_SUCH_FIELD)
        return {};
    auto sprite = editor["preview_sprite"];
    if (sprite.error() == simdjson::NO_SUCH_FIELD)
        return {};
    const std::filesystem::path relative{sprite.get_string().value()};
    if (relative.empty() || relative.has_root_path())
        throw std::runtime_error("Expected a clip-relative preview sprite path");
    return (std::filesystem::absolute(path).parent_path() / relative).lexically_normal();
}

SlopFile ReadFile(const std::filesystem::path& path,
                  std::filesystem::path* preview_sprite = nullptr, const SceneRegistry* types = nullptr) {
    if (preview_sprite)
        preview_sprite->clear();
    try {
        auto input = simdjson::padded_string::load(path.native()).value();
        simdjson::ondemand::parser parser;
        auto doc = parser.iterate(input).value();
        if (auto error = doc.validate())
            throw simdjson::simdjson_error(error);
        auto root = doc.get_object().value();
        if (root["version"].get_uint64().value() != 1)
            throw std::runtime_error("Unsupported .slop version");
        const auto type = root["type"].get_string().value();
        if (type == "prefab") {
            return ReadPrefab(root, types ? *types : ComponentRegistry());
        }
        if (type == "project") {
            ProjectDefinition project;
            project.Name = root["name"].get_string().value();
            auto data = root["data"].get_object().value();
            const auto root_dir = std::filesystem::absolute(path).parent_path();
            project.Module = root_dir / ReadRelativePath(data["module"].get_string().value(), "module");
            project.Assets = root_dir / ReadRelativePath(data["assets"].get_string().value(), "assets");
            if (auto dir = data["animations"]; dir.error() != simdjson::NO_SUCH_FIELD)
                project.AnimationDirectory = ReadRelativePath(dir.get_string().value(), "animations");
            if (auto dir = data["particles"]; dir.error() != simdjson::NO_SUCH_FIELD)
                project.ParticleDirectory = ReadRelativePath(dir.get_string().value(), "particles");
            if (auto dirs = data["textures"]; dirs.error() != simdjson::NO_SUCH_FIELD) {
                for (auto dir : dirs.get_array().value())
                    project.TextureDirectories.push_back(ReadRelativePath(dir.get_string().value(), "textures"));
            }
            if (auto dir = data["audio"]; dir.error() != simdjson::NO_SUCH_FIELD)
                project.AudioDirectory = ReadRelativePath(dir.get_string().value(), "audio");
            ReadProjectScenes(data, project);
            project.Window.Title = project.Name;
            ReadWindow(data, project.Window);
            return project;
        }
        if (type == "animation_clip") {
            if (preview_sprite)
                *preview_sprite = ReadPreviewSprite(root, path);
            return ReadAnimation(root);
        }
        if (type == "particle2d")
            return ReadParticle(root);
        if (type == "scene")
            return ReadScene(root, std::filesystem::absolute(path).parent_path(), types ? *types : ComponentRegistry());
        throw std::runtime_error("Unsupported .slop type: " + std::string(type));
    } catch (const std::exception& error) {
        throw std::runtime_error(path.string() + ": " + error.what());
    }
}

} // namespace

void ReloadParticleAsset(ParticleEmitter2D& emitter) {
    if (emitter.AssetPath.empty())
        return;
    try {
        emitter.Particle = LoadParticle2D(emitter.AssetPath);
        emitter.LoadError.clear();
    } catch (const std::runtime_error& error) {
        // Keep broken links editable without previewing the default effect.
        emitter.Particle.Count = 0;
        emitter.LoadError = error.what();
    }
}

SlopFile LoadSlopFile(const std::filesystem::path& path, std::filesystem::path* preview_sprite, const SceneRegistry* types) {
    auto file = ReadFile(path, preview_sprite, types);
    if (auto* scene = std::get_if<SceneDefinition>(&file)) {
        for (auto& node : scene->Entities)
            if (node.Emitter)
                ReloadParticleAsset(*node.Emitter);
    }
    return file;
}

ProjectDefinition LoadProject(const std::filesystem::path& path) {
    auto file = ReadFile(path);
    auto* project = std::get_if<ProjectDefinition>(&file);
    if (!project)
        throw std::runtime_error("Expected a project file: " + path.string());
    if (!std::filesystem::is_directory(project->Assets))
        throw std::runtime_error("Missing asset directory: " + project->Assets.string());
    return std::move(*project);
}

ParticleDefinition2D LoadParticle2D(const std::filesystem::path& path) {
    // Parse only the target, never follow links in a wrongly assigned scene.
    auto file = ReadFile(path);
    if (auto* p = std::get_if<ParticleDefinition2D>(&file))
        return std::move(*p);
    throw std::runtime_error("Expected a particle2d file: " + path.string());
}

AnimationClip LoadAnimationClip(const std::filesystem::path& path) {
    auto file = ReadFile(path);
    if (auto* clip = std::get_if<AnimationClip>(&file))
        return std::move(*clip);
    throw std::runtime_error("Expected an animation_clip file: " + path.string());
}

void SaveAnimationClip(const std::filesystem::path& path, const AnimationClip& clip,
                       const std::filesystem::path& preview_sprite) {
    Builder out;
    out.append_raw(R"({"version":1,"type":"animation_clip",)");
    if (!preview_sprite.empty()) {
        const auto directory = std::filesystem::absolute(path).lexically_normal().parent_path();
        const auto relative = std::filesystem::absolute(preview_sprite)
                                  .lexically_normal()
                                  .lexically_relative(directory);
        if (relative.empty() || !simdjson::validate_utf8(relative.generic_string()))
            throw std::runtime_error("Cannot save a relative preview sprite path");
        out.append_raw(R"("editor":{)");
        out.append_key_value("preview_sprite", relative.generic_string());
        out.append_raw("},");
    }
    out.append_raw(R"("data":{"tracks":[)");
    bool first = true;
    for (const auto& track : clip.Tracks) {
        if (!first)
            out.append_comma();
        first = false;
        std::visit([&](const auto& value) { WriteTrack(out, value); }, track);
    }
    out.append_raw("\n  ]}}\n");
    WriteFile(path, out);
}

static void WritePrefab(Builder& out, const PrefabOverrides& changes) {
    out.append_key_value("name", changes.Name);
    auto write_components = [&](const ComponentOverrides& components) {
        out.append_raw(":{");
        bool first = true;
        for (const auto& [name, fields] : components) {
            if (!first)
                out.append_comma();
            first = false;
            out.escape_and_append_with_quotes(name);
            if (fields)
                WriteFields(out, *fields);
            else
                out.append_raw(":null");
        }
        out.append_raw("}");
    };
    out.append_raw(R"(,"components")");
    write_components(changes.Components);
    if (!changes.Children.empty()) {
        out.append_raw(R"(,"children":{)");
        bool first = true;
        for (const auto& [key, components] : changes.Children) {
            if (!first)
                out.append_comma();
            first = false;
            out.escape_and_append_with_quotes(key);
            write_components(components);
        }
        out.append_raw("}");
    }
}

void SavePrefabOverrides(const std::filesystem::path& path, const PrefabOverrides& changes) {
    Builder out;
    out.append_raw(R"({"version":1,"type":"prefab",)");
    WritePrefab(out, changes);
    out.append_raw("}\n");
    WriteFile(path, out);
}

void SaveScene(const std::filesystem::path& path, const SceneDefinition& scene, const SceneRegistry& types) {
    Validate(scene, types);
    Builder out;
    out.append_raw(R"({"version":1,"type":"scene",)");
    out.append_key_value("name", scene.Name);
    out.append_raw(R"(,"data":{"entities":[)");
    bool first = true;
    for (const auto& node : scene.Entities) {
        if (!first)
            out.append_comma();
        first = false;
        out.append_raw("\n  {");
        out.append_key_value("id", node.Id);
        out.append_comma();
        out.append_key_value("name", node.Name);
        if (!node.Visible)
            out.append_raw(R"(,"visible":false)");
        if (!node.Parent.empty()) {
            out.append_comma();
            out.append_key_value("parent", node.Parent);
        }
        if (node.Prefab) {
            out.append_raw(R"(,"prefab":{)");
            WritePrefab(out, *node.Prefab);
            out.append_raw("}");
        }
        const auto& t = node.Local;
        out.append_raw(R"(,"components":{"Transform":{"position":)");
        WriteVector(out, t.Position);
        out.append_raw(R"(,"rotation":)");
        WriteVector(out, glm::vec4{t.Rotation.x, t.Rotation.y, t.Rotation.z, t.Rotation.w});
        out.append_raw(R"(,"scale":)");
        WriteVector(out, t.Scale);
        out.append_raw("}");
        if (node.Sprite) {
            out.append_raw(R"(,"Sprite2D":{)");
            out.append_key_value("texture", node.Sprite->TexturePath);
            out.append_raw(R"(,"size":)");
            WriteVector(out, node.Sprite->Size);
            out.append_raw(R"(,"color":)");
            WriteVector(out, node.Sprite->Color);
            out.append_raw("}");
        }
        if (node.Camera) {
            out.append_raw(R"(,"Camera2D":{"size":)");
            WriteVector(out, node.Camera->Size);
            out.append_raw("}");
        }
        if (node.Emitter && !node.Emitter->AssetPath.empty()) {
            const auto dest = std::filesystem::absolute(path).lexically_normal();
            const auto& asset = node.Emitter->AssetPath;
            const auto relative = asset.lexically_relative(dest.parent_path());
            if (relative.empty() || asset.extension() != ".slop" || asset == dest ||
                !simdjson::validate_utf8(relative.generic_string()))
                throw std::runtime_error("Invalid particle asset path");
            out.append_raw(R"(,"ParticleEmitter2D":{)");
            out.append_key_value("asset", relative.generic_string());
            out.append_raw("}");
        } else if (node.Emitter) {
            out.append_raw(R"(,"ParticleEmitter2D":{"name":)");
            WriteParticleFields(out, node.Emitter->Particle);
            out.append_raw("}");
        }
        for (const auto& [name, fields] : node.Components) {
            out.append_comma();
            out.escape_and_append_with_quotes(name);
            WriteFields(out, fields);
        }
        out.append_raw("}}");
    }
    out.append_raw("\n]}}\n");
    WriteFile(path, out);
}

void SaveParticle2D(const std::filesystem::path& path, const ParticleDefinition2D& p) {
    Validate(p);
    Builder out;
    out.append_raw("{\n  \"version\": 1,\n  \"type\": \"particle2d\",\n  \"name\": ");
    WriteParticleFields(out, p);
    out.append_raw("\n}\n");
    WriteFile(path, out);
}
} // namespace slop
