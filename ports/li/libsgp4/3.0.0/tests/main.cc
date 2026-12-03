#include <cmath>
#include <cstdio>
#include <string>

#include <libsgp4/Eci.h>
#include <libsgp4/SGP4.h>
#include <libsgp4/Tle.h>
#include <libsgp4/TleException.h>

using namespace libsgp4;

static int failures = 0;

static void near(const char* what, double got, double want, double tol)
{
    if (!(std::fabs(got - want) <= tol))
    {
        std::printf("FAIL %s: got %.9f want %.9f\n", what, got, want);
        ++failures;
    }
}

static void check(const char* what, bool ok)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

int main()
{
    // Vallado's verification satellite 00005 (SGP4-VER.TLE; upstream's
    // tests/test_sgp4.cpp:11-12 and :37-58 give these values and tolerances).
    const std::string line1 = "1 00005U 58002B   00179.78495062  .00000023  00000-0  28098-4 0  4753";
    const std::string line2 = "2 00005  34.2682 348.7242 1859667 331.7664  19.3264 10.82419157413667";
    Tle tle("VANGUARD 1", line1, line2);

    check("name", tle.Name() == "VANGUARD 1");
    check("norad", tle.NoradNumber() == 5u);
    check("designator", tle.IntDesignator() == "58002B  ");
    check("orbit", tle.OrbitNumber() == 41366u);
    near("inclination", tle.Inclination(true), 34.2682, 1e-9);
    near("raan", tle.RightAscendingNode(true), 348.7242, 1e-9);
    near("eccentricity", tle.Eccentricity(), 0.1859667, 1e-12);
    near("arg perigee", tle.ArgumentPerigee(true), 331.7664, 1e-9);
    near("mean anomaly", tle.MeanAnomaly(true), 19.3264, 1e-9);
    near("mean motion", tle.MeanMotion(), 10.82419157, 1e-9);
    near("bstar", tle.BStar(), 0.28098e-4, 1e-12);
    check("epoch year", tle.Epoch().Year() == 2000);
    check("epoch month", tle.Epoch().Month() == 6);
    check("epoch day", tle.Epoch().Day() == 27);

    SGP4 model(tle);
    Eci at0 = model.FindPosition(0.0);
    near("x0", at0.Position().x, 7022.46529267, 1e-3);
    near("y0", at0.Position().y, -1400.08296756, 1e-3);
    near("z0", at0.Position().z, 0.03995155, 1e-3);
    near("vx0", at0.Velocity().x, 1.893841015, 1e-6);
    near("vy0", at0.Velocity().y, 6.405893759, 1e-6);
    near("vz0", at0.Velocity().z, 4.534807250, 1e-6);

    Eci at360 = model.FindPosition(360.0);
    near("x360", at360.Position().x, -7154.03120202, 1e-3);
    near("y360", at360.Position().y, -3783.17682504, 1e-3);
    near("z360", at360.Position().z, -3536.19412294, 1e-3);
    near("vx360", at360.Velocity().x, 4.741887409, 1e-6);
    near("vy360", at360.Velocity().y, -4.151817765, 1e-6);
    near("vz360", at360.Velocity().z, -2.093935425, 1e-6);

    // A line shorter than 69 characters is rejected (Tle.cpp:149).
    bool thrown = false;
    try
    {
        Tle bad("1 00005", line2);
    }
    catch (const TleException&)
    {
        thrown = true;
    }
    check("malformed tle throws", thrown);

    if (failures == 0)
    {
        std::printf("ok\n");
    }
    return failures == 0 ? 0 : 1;
}
