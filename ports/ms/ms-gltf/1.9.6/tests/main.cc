#include <GLTFSDK/BufferBuilder.h>
#include <GLTFSDK/Deserialize.h>
#include <GLTFSDK/Exceptions.h>
#include <GLTFSDK/GLBResourceReader.h>
#include <GLTFSDK/GLBResourceWriter.h>
#include <GLTFSDK/GLTF.h>
#include <GLTFSDK/IStreamReader.h>
#include <GLTFSDK/IStreamWriter.h>
#include <GLTFSDK/Schema.h>
#include <GLTFSDK/SchemaValidation.h>
#include <GLTFSDK/Serialize.h>

#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace Microsoft::glTF;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

// Files in memory, by URI.
class MemoryStreams : public IStreamWriter, public IStreamReader {
 public:
  std::shared_ptr<std::ostream> GetOutputStream(const std::string& uri) const override {
    return files[uri] = std::make_shared<std::stringstream>();
  }
  std::shared_ptr<std::istream> GetInputStream(const std::string& uri) const override {
    return files.at(uri);
  }
  mutable std::map<std::string, std::shared_ptr<std::stringstream>> files;
};

// The message of the ValidationException that validating json against the
// bundled schema uri throws, or "" without one.
std::string SchemaError(const char* uri, const char* json) {
  rapidjson::Document document;
  document.Parse(json);
  try {
    ValidateDocumentAgainstSchema(document, uri, GetDefaultSchemaLocator(SchemaFlags::None));
  } catch (const ValidationException& e) {
    return e.what();
  }
  return "";
}

void Run() {
  const std::vector<uint16_t> indices = {0, 1, 2};
  const std::vector<float> positions = {0, 0, 0, 1, 0, 0, 0, 1, 0};
  auto streams = std::make_shared<MemoryStreams>();

  // A one-triangle GLB, built as upstream's Serialize sample builds it.
  Document written;
  std::string indicesId, positionsId;
  {
    auto glbWriter = std::make_unique<GLBResourceWriter>(streams);
    GLBResourceWriter& writer = *glbWriter;
    BufferBuilder builder(std::move(glbWriter));
    builder.AddBuffer(GLB_BUFFER_ID);
    builder.AddBufferView(BufferViewTarget::ELEMENT_ARRAY_BUFFER);
    indicesId = builder.AddAccessor(indices, {TYPE_SCALAR, COMPONENT_UNSIGNED_SHORT}).id;
    builder.AddBufferView(BufferViewTarget::ARRAY_BUFFER);
    const AccessorDesc desc = {TYPE_VEC3, COMPONENT_FLOAT, false, {0, 0, 0}, {1, 1, 0}};
    positionsId = builder.AddAccessor(positions, desc).id;
    builder.Output(written);

    Material material;
    material.name = "blue";
    material.metallicRoughness.baseColorFactor = Color4(0.0f, 0.0f, 1.0f, 1.0f);
    material.metallicRoughness.metallicFactor = 0.25f;
    MeshPrimitive primitive;
    primitive.materialId =
        written.materials.Append(std::move(material), AppendIdPolicy::GenerateOnEmpty).id;
    primitive.indicesAccessorId = indicesId;
    primitive.attributes[ACCESSOR_POSITION] = positionsId;
    Mesh mesh;
    mesh.primitives.push_back(std::move(primitive));
    Node node;
    node.name = "triangle";
    node.translation = Vector3(1.0f, 2.0f, 3.0f);
    node.meshId = written.meshes.Append(std::move(mesh), AppendIdPolicy::GenerateOnEmpty).id;
    Scene scene;
    scene.nodes.push_back(
        written.nodes.Append(std::move(node), AppendIdPolicy::GenerateOnEmpty).id);
    written.SetDefaultScene(std::move(scene), AppendIdPolicy::GenerateOnEmpty);
    writer.Flush(Serialize(written), "triangle.glb");
  }

  const std::string glb = streams->files.at("triangle.glb")->str();
  auto u32 = [&glb](size_t at) {
    uint32_t value = 0;
    for (size_t i = 4; i-- > 0;) value = value << 8 | static_cast<uint8_t>(glb.at(at + i));
    return value;
  };
  check(glb.compare(0, 4, "glTF") == 0 && u32(4) == 2 && u32(8) == glb.size(),
        "GLB header: magic, version 2, length");

  GLBResourceReader reader(streams, streams->GetInputStream("triangle.glb"));
  const Document read = Deserialize(reader.GetJson());
  check(Serialize(read) == Serialize(written), "the GLB's manifest round-trips");
  check(reader.ReadBinaryData<uint16_t>(read, read.accessors.Get(indicesId)) == indices,
        "index data");
  check(reader.ReadBinaryData<float>(read, read.accessors.Get(positionsId)) == positions,
        "position data");
  const Accessor& accessor = read.accessors.Get(positionsId);
  check(accessor.count == 3 && accessor.min == std::vector<float>({0, 0, 0}) &&
            accessor.max == std::vector<float>({1, 1, 0}),
        "position accessor");
  const Node& node = read.nodes.Get(read.GetDefaultScene().nodes.at(0));
  check(node.name == "triangle" && node.translation == Vector3(1.0f, 2.0f, 3.0f), "node");
  const Material& material =
      read.materials.Get(read.meshes.Get(node.meshId).primitives.at(0).materialId);
  check(material.name == "blue" && material.metallicRoughness.metallicFactor == 0.25f, "material");

  // The schemas the build script generates, which Deserialize validates
  // against by default.
  check(GetDefaultSchemaUriMap().size() == 33, "33 bundled schemas");
  std::string rejected;
  try {
    Deserialize(R"({"asset":{"version":"2.0"},"nodes":[{"scale":[1,2]}]})");
  } catch (const ValidationException& e) {
    rejected = e.what();
  }
  check(rejected == "Schema violation at #/nodes/0/scale due to minItems",
        "Deserialize rejects a node scale of two numbers");
  check(SchemaError(SCHEMA_URI_ASSET, R"({"version":"2.0"})").empty(), "a valid asset");
  check(SchemaError(SCHEMA_URI_ASSET, "{}") == "Schema violation at # due to required",
        "asset.version is required");
  check(SchemaError(SCHEMA_URI_ASSET, R"({"version":"two"})") ==
            "Schema violation at #/version due to pattern",
        "asset.version matches its pattern");
}

}  // namespace

int main() {
  try {
    Run();
  } catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
  }
  return failures == 0 ? 0 : 1;
}
