#include "engine/serialization/particle_serializer.h"

#include <simdjson.h>

#include <cmath>
#include <fstream>
#include <stdexcept>
#include <system_error>

namespace slop {
namespace {
using Builder = simdjson::builder::string_builder;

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
            throw std::runtime_error("Too many particle vector components");
        result[i++] = value.get_float().value();
    }
    if (i != result.length())
        throw std::runtime_error("Missing particle vector components");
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

ParticleDefinition2D ReadParticle(simdjson::ondemand::document& doc) {
    if (auto error = doc.validate())
        throw simdjson::simdjson_error(error);
    auto root = doc.get_object().value();
    if (root["version"].get_uint64().value() != 1 ||
        root["type"].get_string().value() != "particle2d")
        throw std::runtime_error("Expected a version 1 particle2d file");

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
} // namespace

ParticleDefinition2D LoadParticle2D(const std::filesystem::path& path) {
    try {
        auto input = simdjson::padded_string::load(path.native()).value();
        simdjson::ondemand::parser parser;
        auto doc = parser.iterate(input).value();
        return ReadParticle(doc);
    } catch (const std::exception& error) {
        throw std::runtime_error(path.string() + ": " + error.what());
    }
}

void SaveParticle2D(const std::filesystem::path& path, const ParticleDefinition2D& p) {
    Validate(p);
    Builder out;
    out.append_raw("{\n  \"version\": 1,\n  \"type\": \"particle2d\",\n  \"name\": ");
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
    out.append_raw("}\n  }\n}\n");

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
        throw std::runtime_error("Cannot save particle file " + path.string());
    }
}

} // namespace slop
