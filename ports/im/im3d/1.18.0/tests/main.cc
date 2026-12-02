#include <im3d.h>

#include <cstdio>
#include <cstring>

static int failures = 0;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,  \
                   #cond);                                                   \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

static void new_frame() {
  Im3d::AppData& ad = Im3d::GetAppData();
  ad.m_viewportSize = Im3d::Vec2(640.0f, 480.0f);
  ad.m_viewOrigin = Im3d::Vec3(0.0f, 0.0f, 5.0f);
  ad.m_viewDirection = Im3d::Vec3(0.0f, 0.0f, -1.0f);
  ad.m_worldUp = Im3d::Vec3(0.0f, 1.0f, 0.0f);
  ad.m_projScaleY = 1.0f;
  ad.m_deltaTime = 1.0f / 60.0f;
  Im3d::NewFrame();
}

int main() {
  CHECK(std::strcmp(IM3D_VERSION, "1.18") == 0);

  new_frame();
  Im3d::BeginLines();
  Im3d::Vertex(0.0f, 0.0f, 0.0f, 2.0f, Im3d::Color_Red);
  Im3d::Vertex(1.0f, 2.0f, 3.0f, 2.0f, Im3d::Color_Red);
  Im3d::End();
  Im3d::EndFrame();

  CHECK(Im3d::GetDrawListCount() == 1);
  if (Im3d::GetDrawListCount() == 1) {
    const Im3d::DrawList& list = Im3d::GetDrawLists()[0];
    CHECK(list.m_primType == Im3d::DrawPrimitive_Lines);
    CHECK(list.m_vertexCount == 2);
    if (list.m_vertexCount == 2) {
      const Im3d::VertexData& v0 = list.m_vertexData[0];
      const Im3d::VertexData& v1 = list.m_vertexData[1];
      CHECK(v0.m_positionSize.x == 0.0f && v0.m_positionSize.y == 0.0f &&
            v0.m_positionSize.z == 0.0f && v0.m_positionSize.w == 2.0f);
      CHECK(v1.m_positionSize.x == 1.0f && v1.m_positionSize.y == 2.0f &&
            v1.m_positionSize.z == 3.0f && v1.m_positionSize.w == 2.0f);
      CHECK(v0.m_color.v == 0xff0000ffu && v1.m_color.v == 0xff0000ffu);
    }
  }

  new_frame();
  Im3d::BeginTriangles();
  Im3d::Vertex(0.0f, 0.0f, 0.0f, 1.0f, Im3d::Color_Green);
  Im3d::Vertex(1.0f, 0.0f, 0.0f, 1.0f, Im3d::Color_Green);
  Im3d::Vertex(0.0f, 1.0f, 0.0f, 1.0f, Im3d::Color_Green);
  Im3d::End();
  Im3d::EndFrame();

  CHECK(Im3d::GetDrawListCount() == 1);
  if (Im3d::GetDrawListCount() == 1) {
    const Im3d::DrawList& list = Im3d::GetDrawLists()[0];
    CHECK(list.m_primType == Im3d::DrawPrimitive_Triangles);
    CHECK(list.m_vertexCount == 3);
    if (list.m_vertexCount == 3) {
      CHECK(list.m_vertexData[2].m_positionSize.y == 1.0f);
      CHECK(list.m_vertexData[2].m_color.v == Im3d::Color_Green.v);
    }
  }

  return failures == 0 ? 0 : 1;
}
