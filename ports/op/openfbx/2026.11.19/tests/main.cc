#include <ofbx.h>

int main() {
    static const ofbx::u8 fbx[] = R"(; FBX 7.4.0 project file
FBXHeaderExtension: {
    FBXHeaderVersion: 1003
    FBXVersion: 7400
}
Objects: {
    Geometry: 1, "Geometry::Triangle", "Mesh" {
        Vertices: *9 { a: 0,0,0, 3,0,0, 0,4,0 }
        PolygonVertexIndex: *3 { a: 2,0,-2 }
    }
    Model: 2, "Model::Triangle", "Mesh" {
        Version: 232
    }
}
Connections: {
    C: "OO",1,2
    C: "OO",2,0
}
)";

    auto* scene = ofbx::load(fbx, sizeof(fbx) - 1, 0);
    if (!scene) return 1;

    const auto* mesh = scene->getMeshCount() == 1 ? scene->getMesh(0) : nullptr;
    bool ok = false;
    if (mesh) {
        const auto p = mesh->getGeometryData().getPositions();
        ok = p.count == 3 && p.values_count == 3 && p.indices && p.values &&
             p.indices[0] == 2 && p.indices[1] == 0 && p.indices[2] == 1 &&
             p.get(0).y == 4 && p.get(2).x == 3;
    }
    scene->destroy();
    return ok ? 0 : 1;
}
