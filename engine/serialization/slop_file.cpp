#include "engine/serialization/slop_file.h"
#include "engine/serialization/animation_serializer.h"
#include "engine/serialization/particle_serializer.h"
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <charconv>
#include <simdjson.h>
#include <yaml-cpp/yaml.h>

#include <cmath>
#include <fstream>
#include <stdexcept>
#include <system_error>

namespace slop {
namespace {
YAML::Node Mapping(const YAML::Node& node) {
    if (!node.IsMap())
        throw std::runtime_error("Expected a YAML mapping");
    std::unordered_set<std::string> keys;
    for (const auto& entry : node) {
        if (!entry.first.IsScalar())
            throw std::runtime_error("Expected a scalar YAML key");
        if (!keys.insert(entry.first.Scalar()).second)
            throw std::runtime_error("Duplicate YAML key: " + entry.first.Scalar());
    }
    return node;
}

YAML::Node Sequence(const YAML::Node& node) {
    if (!node.IsSequence())
        throw std::runtime_error("Expected a YAML sequence");
    return node;
}

std::string String(const YAML::Node& node) {
    if (!node.IsScalar() || !simdjson::validate_utf8(node.Scalar()))
        throw std::runtime_error("Expected a YAML string");
    return node.Scalar();
}

YAML::Node Document(const char* type) {
    YAML::Node root;
    root["version"] = 1;
    root["type"] = type;
    return root;
}

// The shortest round-trip representation keeps authored vectors readable.
template <typename T> std::string Number(T value) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (result.ec != std::errc{} || !std::isfinite(value))
        throw std::runtime_error("Expected a finite number");
    return {buffer, result.ptr};
}

std::filesystem::path ReadRelativePath(std::string_view value, const std::string& key) {
    std::filesystem::path path{value};
    path = path.lexically_normal();
    if (path.empty() || path.has_root_path() || value.contains('\0') || *path.begin() == "..")
        throw std::runtime_error("Expected relative path for " + key);
    return path;
}

AudioCue ReadAudioCue(const YAML::Node& root) {
    AudioCue cue;
    cue.Clip = ReadRelativePath(String(root["clip"]), "clip").generic_string();
    if (auto field = root["bus"]) {
        const auto bus = String(field);
        if (bus == "ui")
            cue.Bus = AudioBus::UI;
        else if (bus == "music")
            cue.Bus = AudioBus::MUSIC;
        else if (bus == "master")
            cue.Bus = AudioBus::MASTER;
        else if (bus != "sfx")
            throw std::runtime_error("Unknown audio bus: " + bus);
    }
    if (auto volume = root["volume"])
        cue.Volume = volume.as<float>();
    if (auto priority = root["priority"])
        cue.Priority = priority.as<int>();
    if (auto duck = root["duck_seconds"]) {
        cue.DuckSeconds = duck.as<float>();
        if (!std::isfinite(cue.DuckSeconds) || cue.DuckSeconds < 0.f)
            throw std::runtime_error("Expected nonnegative duck duration");
    }
    if (auto restart = root["restart_oldest"])
        cue.RestartOldest = restart.as<bool>();
    if (auto pitch = root["pitch"]) {
        if (pitch.IsScalar()) {
            cue.MinPitch = cue.MaxPitch = pitch.as<float>();
        } else if (pitch.IsSequence() && pitch.size() == 2) {
            cue.MinPitch = pitch[0].as<float>();
            cue.MaxPitch = pitch[1].as<float>();
        } else {
            throw std::runtime_error("Expected pitch multiplier or [min, max]");
        }
    }
    if (!std::isfinite(cue.Volume) || cue.Volume < 0.f)
        throw std::runtime_error("Expected nonnegative audio volume");
    if (!std::isfinite(cue.MinPitch) || !std::isfinite(cue.MaxPitch) ||
        cue.MinPitch <= 0.f || cue.MinPitch > cue.MaxPitch)
        throw std::runtime_error("Invalid audio pitch range");
    return cue;
}

void ReadWindow(const YAML::Node& data, WindowConfig& config) {
    auto field = data["window"];
    if (!field)
        return;

    auto window = Mapping(field);
    if (auto title = window["title"])
        config.Title = String(title);
    auto dimension = [&](const char* key, int fallback) {
        auto field = window[key];
        if (!field)
            return fallback;
        auto size = field.as<std::int64_t>();
        if (size <= 0 || !std::in_range<int>(size))
            throw std::runtime_error(std::string("Invalid window ") + key);
        return static_cast<int>(size);
    };
    config.Width = dimension("width", config.Width);
    config.Height = dimension("height", config.Height);
    if (auto resize = window["resizable"])
        config.Resizable = resize.as<bool>();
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

template <class Vec> Vec ReadVector(const YAML::Node& array) {
    Vec result{};
    int i = 0;
    for (auto value : array) {
        if (i == result.length())
            throw std::runtime_error("Too many vector components");
        result[i++] = value.as<float>();
    }
    if (i != result.length())
        throw std::runtime_error("Missing vector components");
    return result;
}

YAML::Node Vector(const auto& vector) {
    YAML::Node result(YAML::NodeType::Sequence);
    result.SetStyle(YAML::EmitterStyle::Flow);
    for (int i = 0; i < vector.length(); ++i)
        result.push_back(Number(vector[i]));
    return result;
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

template <class T> AnimationTrack<T> ReadTrack(const YAML::Node& track) {
    auto path = String(track["path"]);
    std::vector<Keyframe<T>> keys;
    for (auto entry : Sequence(track["keys"])) {
        auto key = Mapping(entry);
        const double time = key["time"].as<double>();
        T value;
        if constexpr (std::is_same_v<T, float>)
            value = key["value"].as<float>();
        else if constexpr (std::is_same_v<T, glm::quat>) {
            const auto q = ReadVector<glm::vec4>(Sequence(key["value"]));
            value = glm::quat(q.w, q.x, q.y, q.z);
        } else
            value = ReadVector<T>(Sequence(key["value"]));
        CheckValue(value);
        const auto mode = key["interpolation"] ? ReadEnum(modes, String(key["interpolation"]))
                                               : Interpolation::LINEAR;
        const auto curve = key["easing"] ? ReadEnum(curves, String(key["easing"])) : Easing::LINEAR;
        keys.push_back({time, value, mode, curve});
    }
    return AnimationTrack<T>(std::move(path), std::move(keys));
}

AnimationClip ReadAnimation(const YAML::Node& root) {
    std::vector<AnimationClip::Track> tracks;
    auto data = Mapping(root["data"]);
    for (auto entry : Sequence(data["tracks"])) {
        auto track = Mapping(entry);
        const auto type = String(track["type"]);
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
            throw std::runtime_error("Unknown animation track type: " + type);
    }
    std::vector<AnimationEvent> events;
    if (auto timeline = data["events"]) {
        for (auto entry : Sequence(timeline)) {
            const auto marker = Mapping(entry);
            AnimationEvent event{marker["time"].as<double>(), String(marker["event"])};
            if (auto target = marker["target"])
                event.Target = String(target);
            if (auto data = marker["data"]) {
                for (auto field : Mapping(data))
                    event.Data.emplace(String(field.first), String(field.second));
            }
            // Version 1 originally stored PlayAudioCue's path directly on the marker.
            if (auto cue = marker["cue"]) {
                if (event.Type != "PlayAudioCue" || !event.Data.emplace("Cue", String(cue)).second)
                    throw std::runtime_error("Unexpected or duplicate animation cue");
            }
            events.push_back(std::move(event));
        }
    }
    return AnimationClip(std::move(tracks), std::move(events));
}

template <class T> YAML::Node WriteTrack(const AnimationTrack<T>& track) {
    if (!simdjson::validate_utf8(track.GetPath()))
        throw std::runtime_error("Expected a UTF-8 animation track path");
    YAML::Node result;
    result["type"] = std::string(TrackType<T>());
    result["path"] = track.GetPath();
    YAML::Node keys(YAML::NodeType::Sequence);
    for (const auto& key : track.GetKeys()) {
        YAML::Node entry;
        entry["time"] = Number(key.Time);
        const auto& v = key.Value;
        if constexpr (std::is_same_v<T, float>)
            entry["value"] = Number(v);
        else if constexpr (std::is_same_v<T, glm::quat>)
            entry["value"] = Vector(glm::vec4{v.x, v.y, v.z, v.w});
        else
            entry["value"] = Vector(v);
        if (key.Mode != Interpolation::LINEAR)
            entry["interpolation"] = std::string(EnumName(modes, key.Mode));
        if (key.Curve != Easing::LINEAR)
            entry["easing"] = std::string(EnumName(curves, key.Curve));
        keys.push_back(entry);
    }
    result["keys"] = keys;
    return result;
}

ParticleDefinition2D ReadParticle(const YAML::Node& root) {
    ParticleDefinition2D p;
    p.Name = String(root["name"]);
    auto data = Mapping(root["data"]);
    auto emission = Mapping(data["emission"]);
    p.Count = emission["count"].as<int>();
    p.Duration = emission["duration"].as<float>();
    p.Loop = emission["loop"].as<bool>();
    auto shape = Mapping(data["shape"]);
    if (String(shape["type"]) != "circle")
        throw std::runtime_error("Unsupported particle shape");
    p.Angle = shape["angle"].as<float>();
    auto velocity = Mapping(data["velocity"]);
    p.MinVelocity = velocity["min"].as<float>();
    p.MaxVelocity = velocity["max"].as<float>();
    p.Gravity = ReadVector<glm::vec2>(Sequence(data["gravity"]));
    p.Drag = data["drag"].as<float>();
    auto size = Mapping(data["size"]);
    p.StartSize = size["start"].as<float>();
    p.EndSize = size["end"].as<float>();
    auto color = Mapping(data["color"]);
    p.StartColor = ReadVector<glm::vec4>(Sequence(color["start"]));
    p.EndColor = ReadVector<glm::vec4>(Sequence(color["end"]));
    Validate(p);
    return p;
}

SceneFields ReadFields(const SceneComponent& type, const YAML::Node& object) {
    SceneFields fields;
    for (auto item : object) {
        const auto& field = type.Field(item.first.Scalar());
        auto value = std::visit(
            [&]<typename T>(T) -> SceneValue {
                if constexpr (std::is_same_v<T, float>)
                    return item.second.as<float>();
                else if constexpr (std::is_same_v<T, int>) {
                    auto number = item.second.as<std::int64_t>();
                    if (!std::in_range<int>(number))
                        throw std::runtime_error("Integer out of range: " + type.Name + "." +
                                                 field.Name);
                    return static_cast<int>(number);
                } else if constexpr (std::is_same_v<T, CollisionFilter3D>) {
                    CollisionFilter3D filter;
                    for (auto entry : Mapping(item.second)) {
                        const auto key = entry.first.Scalar();
                        if (key == "Category")
                            filter.Category = entry.second.as<std::uint64_t>();
                        else if (key == "Mask")
                            filter.Mask = entry.second.as<std::uint64_t>();
                        else
                            throw std::runtime_error("Unknown collision filter field: " + key);
                    }
                    return filter;
                } else if constexpr (std::is_same_v<T, bool>)
                    return item.second.as<bool>();
                else if constexpr (std::is_same_v<T, std::string>)
                    return String(item.second);
                else
                    return ReadVector<T>(Sequence(item.second));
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
                        else if constexpr (std::is_same_v<T, std::string> ||
                                           std::is_same_v<T, CollisionFilter3D>)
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

PrefabOverrides ReadPrefab(const YAML::Node& root, const SceneRegistry& registry) {
    PrefabOverrides changes{String(root["name"]), {}};
    auto read_components = [&](const YAML::Node& object, ComponentOverrides& components) {
        for (auto item : object) {
            const auto& component = FindSceneComponent(item.first.Scalar(), registry);
            auto [it, inserted] = components.try_emplace(component.Name);
            if (!inserted)
                throw std::runtime_error("Duplicate component: " + component.Name);
            if (!item.second.IsNull())
                it->second = ReadFields(component, Mapping(item.second));
        }
    };
    if (auto components = root["components"])
        read_components(Mapping(components), changes.Components);
    auto children = root["children"];
    if (children) {
        for (auto child : Mapping(children)) {
            auto [it, inserted] = changes.Children.try_emplace(std::string(child.first.Scalar()));
            if (!inserted)
                throw std::runtime_error("Duplicate prefab child: " + it->first);
            read_components(Mapping(child.second), it->second);
        }
    }
    return changes;
}

SceneDefinition ReadScene(const YAML::Node& root, const std::filesystem::path& directory,
                          const SceneRegistry& types) {
    SceneDefinition scene;
    scene.Name = String(root["name"]);
    const auto data = Mapping(root["data"]);
    for (auto item : Sequence(data["entities"])) {
        SceneNode node;
        auto object = Mapping(item);
        node.Id = String(object["id"]);
        node.Name = object["name"] ? String(object["name"]) : node.Id;
        auto visible = object["visible"];
        if (visible)
            node.Visible = visible.as<bool>();
        auto prefab = object["prefab"];
        if (prefab) {
            if (prefab.IsScalar())
                node.Prefab = PrefabOverrides{String(prefab), {}};
            else
                node.Prefab = ReadPrefab(Mapping(prefab), types);
        }
        auto parent = object["parent"];
        if (parent)
            node.Parent = String(parent);
        if (!object["components"]) {
            scene.Entities.push_back(std::move(node));
            continue;
        }
        for (auto component : Mapping(object["components"])) {
            const auto key = component.first.Scalar();
            if (key == "Sprite2D") {
                if (node.Sprite)
                    throw std::runtime_error("Duplicate Sprite2D");
                auto data = Mapping(component.second);
                auto& sprite = node.Sprite.emplace();
                if (data["texture"])
                    sprite.TexturePath = String(data["texture"]);
                if (data["size"])
                    sprite.Size = ReadVector<glm::vec2>(Sequence(data["size"]));
                if (data["color"])
                    sprite.Color = ReadVector<glm::vec4>(Sequence(data["color"]));
                continue;
            }
            if (key == "Camera2D") {
                if (node.Camera)
                    throw std::runtime_error("Duplicate Camera2D");
                auto data = Mapping(component.second);
                auto& camera = node.Camera.emplace();
                if (data["size"])
                    camera.Size = ReadVector<glm::vec2>(Sequence(data["size"]));
                continue;
            }
            if (key == "ParticleEmitter2D") {
                if (node.Emitter)
                    throw std::runtime_error("Duplicate ParticleEmitter2D");
                auto emitter = Mapping(component.second);
                auto asset = emitter["asset"];
                if (!asset) {
                    node.Emitter = ParticleEmitter2D{ReadParticle(emitter)};
                } else {
                    std::filesystem::path relative{String(asset)};
                    if (relative.empty() || relative.is_absolute() ||
                        relative.extension() != ".slop")
                        throw std::runtime_error("Expected a scene-relative particle .slop path");
                    if (emitter["data"])
                        throw std::runtime_error("Cannot mix linked and inline particle settings");
                    node.Emitter.emplace().AssetPath = (directory / relative).lexically_normal();
                }
                continue;
            }
            if (key != "Transform") {
                const auto& type = FindSceneComponent(key, types);
                auto fields = ReadFields(type, Mapping(component.second));
                if (!node.Components.emplace(type.Name, std::move(fields)).second)
                    throw std::runtime_error("Duplicate component: " + type.Name);
                continue;
            }
            auto transform = Mapping(component.second);
            if (auto position = transform["position"])
                node.Local.Position = ReadVector<glm::vec3>(Sequence(position));
            if (auto rotation = transform["rotation"]) {
                const auto q = ReadVector<glm::vec4>(Sequence(rotation));
                node.Local.Rotation = glm::quat{q.w, q.x, q.y, q.z};
            }
            if (auto scale = transform["scale"])
                node.Local.Scale = ReadVector<glm::vec3>(Sequence(scale));
        }
        scene.Entities.push_back(std::move(node));
    }
    Validate(scene, types);
    return scene;
}

void WriteParticleFields(YAML::Node root, const ParticleDefinition2D& p) {
    root["name"] = p.Name;
    auto data = root["data"];
    data["emission"]["count"] = p.Count;
    data["emission"]["duration"] = Number(p.Duration);
    data["emission"]["loop"] = p.Loop;
    data["shape"]["type"] = "circle";
    data["shape"]["angle"] = Number(p.Angle);
    data["velocity"]["min"] = Number(p.MinVelocity);
    data["velocity"]["max"] = Number(p.MaxVelocity);
    data["gravity"] = Vector(p.Gravity);
    data["drag"] = Number(p.Drag);
    data["size"]["start"] = Number(p.StartSize);
    data["size"]["end"] = Number(p.EndSize);
    data["color"]["start"] = Vector(p.StartColor);
    data["color"]["end"] = Vector(p.EndColor);
}

YAML::Node WriteFields(const SceneFields& fields) {
    YAML::Node result(YAML::NodeType::Map);
    for (const auto& [key, value] : fields) {
        std::visit(
            [&]<typename T>(const T& v) {
                if constexpr (std::is_same_v<T, float>)
                    result[key] = Number(v);
                else if constexpr (std::is_arithmetic_v<T> || std::is_same_v<T, std::string>)
                    result[key] = v;
                else if constexpr (std::is_same_v<T, CollisionFilter3D>) {
                    result[key]["Category"] = v.Category;
                    result[key]["Mask"] = v.Mask;
                } else
                    result[key] = Vector(v);
            },
            value);
    }
    return result;
}

void WriteFile(const std::filesystem::path& path, const YAML::Node& root) {
    YAML::Emitter out;
    out << root;
    if (!out.good())
        throw std::runtime_error(out.GetLastError());
    // Only replace the previous asset after the complete document reaches disk.

    auto temporary = path;
    temporary += ".tmp";
    std::ofstream file(temporary, std::ios::binary | std::ios::noreplace);
    if (!file)
        throw std::runtime_error("Cannot create " + temporary.string());
    file << out.c_str() << '\n';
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

std::filesystem::path ReadPreviewSprite(const YAML::Node& root, const std::filesystem::path& path) {
    auto editor = root["editor"];
    if (!editor)
        return {};
    auto sprite = editor["preview_sprite"];
    if (!sprite)
        return {};
    const std::filesystem::path relative{String(sprite)};
    if (relative.empty() || relative.has_root_path())
        throw std::runtime_error("Expected a clip-relative preview sprite path");
    return (std::filesystem::absolute(path).parent_path() / relative).lexically_normal();
}

SlopFile ReadFile(const std::filesystem::path& path,
                  std::filesystem::path* preview_sprite = nullptr,
                  const SceneRegistry* types = nullptr) {
    if (preview_sprite)
        preview_sprite->clear();
    try {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open .slop file");
        const auto documents = YAML::LoadAll(input);
        if (documents.size() != 1)
            throw std::runtime_error("Expected one YAML document per .slop file");
        const auto root = Mapping(documents.front());

        if (root["version"].as<std::uint64_t>() != 1)
            throw std::runtime_error("Unsupported .slop version");
        const auto type = String(root["type"]);
        if (type == "prefab") {
            return ReadPrefab(root, types ? *types : ComponentRegistry());
        }
        if (type == "project") {
            ProjectDefinition project;
            project.Name = String(root["name"]);
            auto data = Mapping(root["data"]);
            const auto root_dir = std::filesystem::absolute(path).parent_path();
            project.Module = root_dir / ReadRelativePath(String(data["module"]), "module");
            project.Assets = root_dir / ReadRelativePath(String(data["assets"]), "assets");
            if (auto startup = data["startup_scene"])
                project.StartupScene = ReadRelativePath(String(startup), "startup_scene").generic_string();
            for (auto key : {"scene_root", "scenes", "animations", "particles", "textures", "audio"})
                if (data[key])
                    throw std::runtime_error(std::string("Remove obsolete project field '") + key +
                                             "'. Assets are discovered under the asset root.");
            project.IndexAssets();
            project.Window.Title = project.Name;
            ReadWindow(data, project.Window);
            return project;
        }
        if (type == "audio_cue")
            return ReadAudioCue(root);
        if (type == "animation_clip") {
            if (preview_sprite)
                *preview_sprite = ReadPreviewSprite(root, path);
            return ReadAnimation(root);
        }
        if (type == "particle2d")
            return ReadParticle(root);
        if (type == "scene")
            return ReadScene(root, std::filesystem::absolute(path).parent_path(),
                             types ? *types : ComponentRegistry());
        throw std::runtime_error("Unsupported .slop type: " + type);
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

SlopFile LoadSlopFile(const std::filesystem::path& path, std::filesystem::path* preview_sprite,
                      const SceneRegistry* types) {
    auto file = ReadFile(path, preview_sprite, types);
    if (auto* scene = std::get_if<SceneDefinition>(&file)) {
        for (auto& node : scene->Entities)
            if (node.Emitter)
                ReloadParticleAsset(*node.Emitter);
    }
    return file;
}

void ProjectDefinition::IndexAssets() {
    namespace fs = std::filesystem;
    if (!fs::is_directory(Assets))
        throw std::runtime_error("Missing asset directory: " + Assets.string());
    Scenes.clear();
    Animations.clear();
    Particles.clear();
    Textures.clear();
    Sounds.clear();
    AudioCues.clear();
    for (const auto& entry : fs::recursive_directory_iterator(Assets)) {
        if (!entry.is_regular_file())
            continue;
        const auto path = entry.path().lexically_relative(Assets);
        const auto ext = path.extension();
        AssetPaths* index = nullptr;
        if (ext == ".slop") {
            // Scene components can only be decoded after the game registers its types.
            std::ifstream input(entry.path(), std::ios::binary);
            if (!input)
                throw std::runtime_error("Cannot open " + path.string());
            try {
                const auto header = YAML::Load(input);
                const auto type = String(header["type"]);
                if (type == "scene")
                    index = &Scenes;
                else if (type == "animation_clip")
                    index = &Animations;
                else if (type == "audio_cue")
                    index = &AudioCues;
                else if (type == "particle2d")
                    index = &Particles;
                else if (type != "prefab" && type != "project")
                    throw std::runtime_error("Unknown asset type: " + type);
            } catch (const std::exception& error) {
                throw std::runtime_error(path.string() + ": " + error.what());
            }
        } else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
            index = &Textures;
        } else if (ext == ".wav") {
            index = &Sounds;
        }
        if (!index)
            continue;
        const auto key = fs::path(path).replace_extension().generic_string();
        auto [it, inserted] = index->emplace(key, path);
        if (!inserted)
            throw std::runtime_error("Ambiguous asset path '" + key + "': " +
                                     it->second.string() + " and " + path.string());
    }
    if (StartupScene && !Scenes.contains(*StartupScene))
        throw std::runtime_error("Unknown startup scene: " + *StartupScene);
}

ProjectDefinition LoadProject(const std::filesystem::path& path) {
    auto file = ReadFile(path);
    auto* project = std::get_if<ProjectDefinition>(&file);
    if (!project)
        throw std::runtime_error("Expected a project file: " + path.string());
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
    auto root = Document("animation_clip");
    if (!preview_sprite.empty()) {
        const auto directory = std::filesystem::absolute(path).lexically_normal().parent_path();
        const auto relative = std::filesystem::absolute(preview_sprite)
                                  .lexically_normal()
                                  .lexically_relative(directory);
        if (relative.empty() || !simdjson::validate_utf8(relative.generic_string()))
            throw std::runtime_error("Cannot save a relative preview sprite path");
        root["editor"]["preview_sprite"] = relative.generic_string();
    }
    YAML::Node tracks(YAML::NodeType::Sequence);
    for (const auto& track : clip.Tracks)
        tracks.push_back(std::visit([](const auto& value) { return WriteTrack(value); }, track));
    root["data"]["tracks"] = tracks;
    for (const auto& event : clip.Events) {
        YAML::Node marker;
        marker["time"] = Number(event.Time);
        if (!simdjson::validate_utf8(event.Type))
            throw std::runtime_error("Expected a UTF-8 animation event name");
        marker["event"] = event.Type;
        for (const auto& [key, value] : event.Data) {
            if (!simdjson::validate_utf8(key) || !simdjson::validate_utf8(value))
                throw std::runtime_error("Expected UTF-8 animation event data");
            marker["data"][key] = value;
        }
        if (!event.Target.empty()) {
            if (!simdjson::validate_utf8(event.Target))
                throw std::runtime_error("Expected a UTF-8 animation event target");
            marker["target"] = event.Target;
        }
        root["data"]["events"].push_back(marker);
    }
    WriteFile(path, root);
}

static void WritePrefab(YAML::Node root, const PrefabOverrides& changes) {
    root["name"] = changes.Name;
    auto write_components = [](const ComponentOverrides& components) {
        YAML::Node result(YAML::NodeType::Map);
        for (const auto& [name, fields] : components)
            result[name] = fields ? WriteFields(*fields) : YAML::Node(YAML::NodeType::Null);
        return result;
    };
    if (!changes.Components.empty())
        root["components"] = write_components(changes.Components);
    for (const auto& [child, components] : changes.Children)
        root["children"][child] = write_components(components);
}

void SavePrefabOverrides(const std::filesystem::path& path, const PrefabOverrides& changes) {
    auto root = Document("prefab");
    WritePrefab(root, changes);
    WriteFile(path, root);
}

void SaveScene(const std::filesystem::path& path, const SceneDefinition& scene,
               const SceneRegistry& types) {
    Validate(scene, types);
    auto root = Document("scene");
    root["name"] = scene.Name;
    YAML::Node entities(YAML::NodeType::Sequence);
    for (const auto& node : scene.Entities) {
        YAML::Node entity;
        entity["id"] = node.Id;
        if (node.Name != node.Id)
            entity["name"] = node.Name;
        if (!node.Visible)
            entity["visible"] = false;
        if (!node.Parent.empty())
            entity["parent"] = node.Parent;
        if (node.Prefab) {
            if (node.Prefab->Components.empty() && node.Prefab->Children.empty())
                entity["prefab"] = node.Prefab->Name;
            else
                WritePrefab(entity["prefab"], *node.Prefab);
        }
        YAML::Node components(YAML::NodeType::Map);
        const auto& t = node.Local;
        if (t.Position != glm::vec3(0))
            components["Transform"]["position"] = Vector(t.Position);
        if (t.Rotation != glm::quat(1, 0, 0, 0))
            components["Transform"]["rotation"] =
                Vector(glm::vec4{t.Rotation.x, t.Rotation.y, t.Rotation.z, t.Rotation.w});
        if (t.Scale != glm::vec3(1))
            components["Transform"]["scale"] = Vector(t.Scale);
        if (node.Sprite) {
            YAML::Node sprite(YAML::NodeType::Map);
            if (!node.Sprite->TexturePath.empty())
                sprite["texture"] = node.Sprite->TexturePath;
            if (node.Sprite->Size != Sprite2D{}.Size)
                sprite["size"] = Vector(node.Sprite->Size);
            if (node.Sprite->Color != Sprite2D{}.Color)
                sprite["color"] = Vector(node.Sprite->Color);
            components["Sprite2D"] = sprite;
        }
        if (node.Camera) {
            YAML::Node camera(YAML::NodeType::Map);
            if (node.Camera->Size != Camera2D{}.Size)
                camera["size"] = Vector(node.Camera->Size);
            components["Camera2D"] = camera;
        }
        if (node.Emitter && !node.Emitter->AssetPath.empty()) {
            const auto dest = std::filesystem::absolute(path).lexically_normal();
            const auto& asset = node.Emitter->AssetPath;
            const auto relative = asset.lexically_relative(dest.parent_path());
            if (relative.empty() || asset.extension() != ".slop" || asset == dest ||
                !simdjson::validate_utf8(relative.generic_string()))
                throw std::runtime_error("Invalid particle asset path");
            components["ParticleEmitter2D"]["asset"] = relative.generic_string();
        } else if (node.Emitter) {
            WriteParticleFields(components["ParticleEmitter2D"], node.Emitter->Particle);
        }
        for (const auto& [name, fields] : node.Components)
            components[name] = WriteFields(fields);
        if (components.size())
            entity["components"] = components;
        entities.push_back(entity);
    }
    root["data"]["entities"] = entities;
    WriteFile(path, root);
}

void SaveParticle2D(const std::filesystem::path& path, const ParticleDefinition2D& p) {
    Validate(p);
    auto root = Document("particle2d");
    WriteParticleFields(root, p);
    WriteFile(path, root);
}
} // namespace slop
