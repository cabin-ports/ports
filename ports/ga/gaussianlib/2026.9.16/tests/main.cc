#include <Gauss/Gauss.h>

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main()
{
    Gs::Vector3f a(1.0f, 2.0f, 3.0f), b(4.0f, 5.0f, 6.0f);
    CHECK(Gs::Dot(a, b) == 32.0f);

    Gs::Vector3f c = Gs::Cross(a, b);
    CHECK(c.x == -3.0f && c.y == 6.0f && c.z == -3.0f);
    CHECK(Gs::Length(Gs::Vector3f(2.0f, 3.0f, 6.0f)) == 7.0f);

    Gs::Matrix3f id;
    for (int r = 0; r < 3; ++r)
        for (int col = 0; col < 3; ++col)
            CHECK(id(r, col) == (r == col ? 1.0f : 0.0f));

    Gs::Matrix3f d{ 2, 0, 0, 0, 4, 0, 0, 0, 8 };
    CHECK(d.Determinant() == 64.0f);

    Gs::Matrix3f inv;
    CHECK(Gs::Inverse(inv, d));
    CHECK(inv(0, 0) == 0.5f && inv(1, 1) == 0.25f && inv(2, 2) == 0.125f);
    CHECK(inv(0, 1) == 0.0f && inv(1, 0) == 0.0f && inv(2, 0) == 0.0f && inv(1, 2) == 0.0f);

    Gs::Vector3f v = d * a;
    CHECK(v.x == 2.0f && v.y == 8.0f && v.z == 24.0f);

    // Off-diagonal: shear x += 2y, so the inverse is x -= 2y and (1,2,3) maps to (5,2,3).
    Gs::Matrix3f shear{ 1, 2, 0, 0, 1, 0, 0, 0, 1 };
    CHECK(Gs::Inverse(inv, shear));
    CHECK(inv(0, 1) == -2.0f && inv(0, 0) == 1.0f && inv(1, 1) == 1.0f && inv(1, 0) == 0.0f);
    Gs::Vector3f w = shear * a;
    CHECK(w.x == 5.0f && w.y == 2.0f && w.z == 3.0f);

    Gs::Matrix3f singular{ 1, 2, 3, 2, 4, 6, 0, 0, 1 };
    CHECK(!Gs::Inverse(inv, singular));
    return 0;
}
