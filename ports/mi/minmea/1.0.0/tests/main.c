#include <minmea.h>

#include <stdio.h>

#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                          \
    }                                                                    \
  } while (0)

int main(void) {
  const char *rmc =
      "$GPRMC,081836.75,A,3751.65,S,14507.36,E,000.0,360.0,130998,011.3,E";
  CHECK(minmea_check(rmc, false));
  CHECK(!minmea_check(rmc, true));
  CHECK(minmea_sentence_id(rmc, false) == MINMEA_SENTENCE_RMC);

  struct minmea_sentence_rmc r;
  CHECK(minmea_parse_rmc(&r, rmc));
  CHECK(r.time.hours == 8 && r.time.minutes == 18 && r.time.seconds == 36 &&
        r.time.microseconds == 750000);
  CHECK(r.valid);
  CHECK(r.latitude.value == -375165 && r.latitude.scale == 100);
  CHECK(r.longitude.value == 1450736 && r.longitude.scale == 100);
  CHECK(r.speed.value == 0 && r.speed.scale == 10);
  CHECK(r.course.value == 3600 && r.course.scale == 10);
  CHECK(r.date.day == 13 && r.date.month == 9 && r.date.year == 98);
  CHECK(r.variation.value == 113 && r.variation.scale == 10);
  CHECK(minmea_tocoord(&r.latitude) < -37.86f &&
        minmea_tocoord(&r.latitude) > -37.87f);

  const char *gga =
      "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47";
  CHECK(minmea_check(gga, true));
  CHECK(minmea_sentence_id(gga, true) == MINMEA_SENTENCE_GGA);
  struct minmea_sentence_gga g;
  CHECK(minmea_parse_gga(&g, gga));
  CHECK(g.time.hours == 12 && g.time.minutes == 35 && g.time.seconds == 19);
  CHECK(g.latitude.value == 4807038 && g.latitude.scale == 1000);
  CHECK(g.longitude.value == 1131000 && g.longitude.scale == 1000);
  CHECK(g.fix_quality == 1 && g.satellites_tracked == 8);
  CHECK(g.hdop.value == 9 && g.hdop.scale == 10);
  CHECK(g.altitude.value == 5454 && g.altitude.scale == 10 &&
        g.altitude_units == 'M');
  CHECK(g.height.value == 469 && g.height_units == 'M');
  float lat = minmea_tocoord(&g.latitude);
  CHECK(lat > 48.117f && lat < 48.118f);
  float lon = minmea_tocoord(&g.longitude);
  CHECK(lon > 11.516f && lon < 11.517f);

  const char *bad =
      "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*48";
  CHECK(!minmea_check(bad, true));
  CHECK(minmea_sentence_id(bad, true) == MINMEA_INVALID);

  const char *gsv =
      "$GPGSV,4,1,13,02,28,259,33,04,12,212,27,05,34,305,30,07,79,138,*7F";
  CHECK(minmea_check(gsv, true));
  CHECK(minmea_sentence_id(gsv, true) == MINMEA_SENTENCE_GSV);
  struct minmea_sentence_gsv v;
  CHECK(minmea_parse_gsv(&v, gsv));
  CHECK(v.total_msgs == 4 && v.msg_nr == 1 && v.total_sats == 13);
  CHECK(v.sats[0].nr == 2 && v.sats[0].elevation == 28 &&
        v.sats[0].azimuth == 259 && v.sats[0].snr.value == 33);
  CHECK(v.sats[3].nr == 7 && v.sats[3].elevation == 79 &&
        v.sats[3].azimuth == 138 && v.sats[3].snr.scale == 0);

  struct timespec ts;
  struct minmea_date d = {14, 2, 14};
  struct minmea_time t = {13, 0, 9, 123456};
  CHECK(minmea_gettime(&ts, &d, &t) == 0);
  CHECK(ts.tv_sec == 1392382809 && ts.tv_nsec == 123456000);
  return 0;
}
