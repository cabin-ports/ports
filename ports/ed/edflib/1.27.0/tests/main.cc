#include <edflib.h>

#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>

#define CHECK(c)                                                              \
  do {                                                                        \
    if (!(c)) {                                                               \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c);   \
      return 1;                                                               \
    }                                                                         \
  } while (0)

int main(void) {
  // The working directory is not writable under the probe's sandbox.
  const char *dir = std::getenv("TMPDIR");
  char path[1024];
  if (!dir) dir = std::getenv("TMP");
  if (!dir) dir = "/tmp";
  std::snprintf(path, sizeof path, "%s/edflib-consumer-cc.edf", dir);
  CHECK(edflib_version() == 127);

  int h = edfopen_file_writeonly(path, EDFLIB_FILETYPE_EDFPLUS, 1);
  CHECK(h >= 0);
  CHECK(edf_set_samplefrequency(h, 0, 10) == 0);
  CHECK(edf_set_physical_maximum(h, 0, 500.0) == 0);
  CHECK(edf_set_physical_minimum(h, 0, -500.0) == 0);
  CHECK(edf_set_digital_maximum(h, 0, 1000) == 0);
  CHECK(edf_set_digital_minimum(h, 0, -1000) == 0);
  CHECK(edf_set_label(h, 0, "Fp1") == 0);
  CHECK(edf_set_physical_dimension(h, 0, "uV") == 0);
  CHECK(edf_set_startdatetime(h, 2020, 3, 4, 5, 6, 7) == 0);
  CHECK(edf_set_patientname(h, "Jane") == 0);
  CHECK(edfwrite_annotation_utf8_hr(h, 50000, -1, "blink") == 0);
  for (int r = 0; r < 3; r++) {
    int buf[10];
    for (int i = 0; i < 10; i++) buf[i] = (r * 10 + i - 15) * 50;
    CHECK(edfwrite_digital_samples(h, buf) == 0);
  }
  CHECK(edfclose_file(h) == 0);

  edflib_hdr_t hdr;
  CHECK(edfopen_file_readonly(path, &hdr, EDFLIB_READ_ALL_ANNOTATIONS) == 0);
  h = hdr.handle;
  CHECK(hdr.filetype == EDFLIB_FILETYPE_EDFPLUS);
  CHECK(hdr.edfsignals == 1);
  CHECK(hdr.datarecords_in_file == 3);
  CHECK(hdr.datarecord_duration == EDFLIB_TIME_DIMENSION);
  CHECK(hdr.file_duration == 3 * EDFLIB_TIME_DIMENSION);
  CHECK(hdr.startdate_year == 2020 && hdr.startdate_month == 3 &&
        hdr.startdate_day == 4);
  CHECK(hdr.starttime_hour == 5 && hdr.starttime_minute == 6 &&
        hdr.starttime_second == 7);
  CHECK(std::strcmp(hdr.patient_name, "Jane") == 0);
  // The header stores labels and units space-padded to their field widths.
  CHECK(std::strcmp(hdr.signalparam[0].label, "Fp1             ") == 0);
  CHECK(std::strcmp(hdr.signalparam[0].physdimension, "uV      ") == 0);
  CHECK(hdr.signalparam[0].smp_in_file == 30);
  CHECK(hdr.signalparam[0].smp_in_datarecord == 10);
  CHECK(hdr.signalparam[0].dig_min == -1000 && hdr.signalparam[0].dig_max == 1000);
  CHECK(hdr.signalparam[0].phys_min == -500.0 && hdr.signalparam[0].phys_max == 500.0);

  CHECK(hdr.annotations_in_file == 1);
  edflib_annotation_t annot;
  CHECK(edf_get_annotation(h, 0, &annot) == 0);
  CHECK(annot.onset == 500000);
  CHECK(std::strcmp(annot.annotation, "blink") == 0);

  int dig[30];
  double phys[30];
  CHECK(edfread_digital_samples(h, 0, 30, dig) == 30);
  CHECK(edfrewind(h, 0) == 0);
  CHECK(edfread_physical_samples(h, 0, 30, phys) == 30);
  for (int k = 0; k < 30; k++) {
    CHECK(dig[k] == (k - 15) * 50);
    CHECK(fabs(phys[k] - (k - 15) * 25.0) < 1e-9);
  }
  CHECK(edfclose_file(h) == 0);

  CHECK(remove(path) == 0);
  return 0;
}
