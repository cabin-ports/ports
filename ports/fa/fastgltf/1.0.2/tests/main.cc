#include <fastgltf/base64.hpp>
#include <fastgltf/core.hpp>
#include <fastgltf/tools.hpp>
#include <fastgltf/types.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <string_view>
#include <variant>

namespace
{
int failures = 0;

void check(bool ok, const char *what)
{
    if (!ok)
    {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

fastgltf::Expected<fastgltf::Asset> load(fastgltf::Parser &parser, std::string_view json)
{
    auto data = fastgltf::GltfDataBuffer::FromBytes(reinterpret_cast<const std::byte *>(json.data()), json.size());
    if (data.error() != fastgltf::Error::None)
        return data.error();
    return parser.loadGltfJson(data.get(), ".", fastgltf::Options::None);
}

// One embedded buffer of the bytes 7, 42, 200, 255, read as four unsigned bytes.
constexpr std::string_view gltf = R"({
  "asset": {"version": "2.0", "generator": "cabin"},
  "buffers": [{"byteLength": 4, "uri": "data:application/octet-stream;base64,ByrI/w=="}],
  "bufferViews": [{"buffer": 0, "byteLength": 4}],
  "accessors": [{"bufferView": 0, "componentType": 5121, "count": 4, "type": "SCALAR"}],
  "nodes": [{"name": "root", "translation": [1, 2, 3]}],
  "scenes": [{"nodes": [0]}],
  "scene": 0
})";

constexpr std::array<std::uint8_t, 4> expected{7, 42, 200, 255};

void checkAsset(const fastgltf::Asset &asset, bool embedded)
{
    check(asset.assetInfo.version.major == 2 && asset.assetInfo.version.minor == 0 &&
              asset.assetInfo.generator == "cabin",
          "asset info");
    check(asset.buffers.size() == 1 && asset.buffers[0].byteLength == 4, "buffer length");
    check(asset.bufferViews.size() == 1 && asset.bufferViews[0].bufferIndex == 0 &&
              asset.bufferViews[0].byteLength == 4,
          "buffer view");
    check(asset.accessors.size() == 1, "accessor count");
    if (asset.accessors.size() == 1)
    {
        const auto &accessor = asset.accessors[0];
        check(accessor.count == 4 && accessor.type == fastgltf::AccessorType::Scalar &&
                  accessor.componentType == fastgltf::ComponentType::UnsignedByte &&
                  accessor.bufferViewIndex == 0U,
              "accessor fields");
    }
    check(asset.nodes.size() == 1 && asset.nodes[0].name == "root", "node name");
    if (asset.nodes.size() == 1)
    {
        const auto *trs = std::get_if<fastgltf::TRS>(&asset.nodes[0].transform);
        check(trs && trs->translation.x() == 1.0f && trs->translation.y() == 2.0f &&
                  trs->translation.z() == 3.0f,
              "node translation");
    }
    check(asset.scenes.size() == 1 && asset.scenes[0].nodeIndices.size() == 1 &&
              asset.scenes[0].nodeIndices[0] == 0,
          "scene nodes");
    check(asset.defaultScene == 0U, "default scene");

    if (!embedded)
        return;
    const auto *array = std::get_if<fastgltf::sources::Array>(&asset.buffers[0].data);
    check(array && array->bytes.size() == 4 && array->bytes[0] == std::byte{7} &&
              array->bytes[3] == std::byte{255},
          "decoded data URI");
    check(fastgltf::validate(asset) == fastgltf::Error::None, "validate");

    std::array<std::uint8_t, 4> copied{};
    fastgltf::copyFromAccessor<std::uint8_t>(asset, asset.accessors[0], copied.data());
    check(copied == expected, "copyFromAccessor");

    std::array<std::uint8_t, 4> iterated{};
    fastgltf::iterateAccessorWithIndex<std::uint8_t>(
        asset, asset.accessors[0], [&](std::uint8_t value, std::size_t index) { iterated.at(index) = value; });
    check(iterated == expected, "iterateAccessorWithIndex");
}

// The same document read from a file, through the memory-mapped and the streaming reader.
void checkFile(fastgltf::Parser &parser)
{
    // A fresh directory per run, so that concurrent runs never share the file.
    std::filesystem::path dir;
    std::random_device random;
    do
        dir = std::filesystem::temp_directory_path() / ("cabin-fastgltf-" + std::to_string(random()));
    while (!std::filesystem::create_directory(dir));
    const auto path = dir / "consumer.gltf";
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << gltf;
    }

#if defined(FASTGLTF_HAS_MEMORY_MAPPED_FILE)
    {
        auto mapped = fastgltf::MappedGltfFile::FromPath(path);
        check(mapped.error() == fastgltf::Error::None && mapped->totalSize() == gltf.size(), "map file");
        if (mapped.error() == fastgltf::Error::None)
        {
            auto asset = parser.loadGltfJson(mapped.get(), path.parent_path());
            check(asset.error() == fastgltf::Error::None, "parse mapped file");
            if (asset.error() == fastgltf::Error::None)
                checkAsset(asset.get(), true);
        }
    }
#endif

    {
        fastgltf::GltfFileStream stream(path);
        check(stream.isOpen() && stream.totalSize() == gltf.size(), "open file stream");
        auto asset = parser.loadGltfJson(stream, path.parent_path());
        check(asset.error() == fastgltf::Error::None, "parse file stream");
        if (asset.error() == fastgltf::Error::None)
            checkAsset(asset.get(), true);
    }

    std::filesystem::remove_all(dir);
}
} // namespace

int main()
{
    fastgltf::Parser parser;

    auto asset = load(parser, gltf);
    check(asset.error() == fastgltf::Error::None, "parse");
    if (asset.error() == fastgltf::Error::None)
    {
        checkAsset(asset.get(), true);

        // The exporter writes the embedded buffer out as a file URI; the rest round-trips.
        fastgltf::Exporter exporter;
        auto exported = exporter.writeGltfJson(asset.get());
        check(exported.error() == fastgltf::Error::None, "export");
        if (exported.error() == fastgltf::Error::None)
        {
            auto reparsed = load(parser, exported->output);
            check(reparsed.error() == fastgltf::Error::None, "reparse export");
            if (reparsed.error() == fastgltf::Error::None)
            {
                checkAsset(reparsed.get(), false);
                check(std::holds_alternative<fastgltf::sources::URI>(reparsed->buffers[0].data), "exported buffer URI");
            }
        }
    }

    checkFile(parser);

    check(load(parser, R"({"buffers": []})").error() == fastgltf::Error::MissingField, "missing asset");
    check(load(parser, R"({"asset": {"version": "2.0"}, "nodes": [)").error() == fastgltf::Error::InvalidJson,
          "truncated JSON");

    auto decoded = fastgltf::base64::decode("Z2xURiAyLjA=");
    check(decoded.error() == fastgltf::Error::None &&
              std::string(decoded->begin(), decoded->end()) == "glTF 2.0",
          "base64 decode");
    check(fastgltf::base64::decode("Z2xU*iAyLjA=").error() == fastgltf::Error::InvalidFileData,
          "base64 rejects invalid characters");
    check(fastgltf::base64::encode(expected.data(), expected.size()) == "ByrI/w==", "base64 encode");

    if (failures != 0)
        return 1;
    std::printf("fastgltf: all checks passed\n");
    return 0;
}
