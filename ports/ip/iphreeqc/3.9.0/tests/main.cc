/*
 * kMinimumDat is database/minimum.dat of the IPhreeqc 3.9.0 release archive
 * (iphreeqc-3.9.0-17591.tar.gz), line for line.  doc/NOTICE of that archive
 * covers it:
 *
 *                             User Rights Notice
 *
 * This software and related material (data and (or) documentation),
 * contained in or furnished in connection with PHREEQC, are made available
 * by the U.S. Geological Survey (USGS) to be used in the public interest
 * and in the advancement of science.  You may, without any fee or cost,
 * use, copy, modify, or distribute this software, and any derivative works
 * thereof, and its supporting documentation, subject to the following
 * restrictions and understandings.
 *
 * If you distribute copies or modifications of the software and related
 * material, make sure the recipients receive a copy of this notice and
 * receive or can get a copy of the original distribution.  If the software
 * and (or) related material are modified and distributed, it must be
 * made clear that the recipients do not have the original and they must
 * be informed of the extent of the modifications.  For example, modified
 * files must include a prominent notice stating the modifications made, the
 * author of the modifications, and the date the modifications were made.
 * This restriction is necessary to guard against problems introduced in the
 * software by others, reflecting negatively on the reputation of the USGS.
 *
 * The software is public property and you therefore have the right to
 * the source code, if desired.
 *
 * You may charge fees for distribution, warranties, and services provided
 * in connection with the software or derivative works thereof.  The name
 * USGS can be used in any advertising or publicity to endorse or promote
 * any products or commercial entity using this software if specific
 * written permission is obtained from the USGS.
 *
 * The user agrees to appropriately acknowledge the authors and the USGS
 * in publications that result from the use of this software or in products
 * that include this software in whole or in part.
 *
 * Although this software program has been used by the U.S. Geological
 * Survey (USGS), no warranty, expressed or implied, is made by the USGS
 * or the U.S. Government as to the accuracy and functioning of the
 * program and related program material nor shall the fact of distribution
 * constitute any such warranty, and no responsibility is assumed by the
 * USGS in connection therewith.
 *
 * The authors, the USGS, and the United States Government are not
 * obligated to provide the user with any support, consulting, training or
 * assistance of any kind with regard to the use, operation, and
 * performance of this software nor to provide the user with any updates,
 * revisions, new versions, or "bug fixes."
 *
 * The user assumes all risk for any damages whatsoever resulting from
 * loss of use, data, or profits arising in connection with the access,
 * use, quality, or performance of this software.
 */
#include <IPhreeqc.hpp>

#include <cmath>
#include <cstdio>
#include <string>

namespace {

const char kMinimumDat[] =
    "SOLUTION_MASTER_SPECIES\n"
    "H H+ -1 H 1.008\n"
    "H(0) H2 0 H\n"
    "H(1) H+ -1 0 1\n"
    "E e- 1 0 0\n"
    "O H2O 0 O 16\n"
    "O(0) O2 0 O\n"
    "O(-2) H2O 0 0\n"
    "SOLUTION_SPECIES\n"
    "H+ = H+\n"
    "\t-gamma 9 0\n"
    "\t-dw 9.31e-9 1000 0.46 1e-10 # The dw parameters are defined in ref. 3\n"
    "e- = e-\n"
    "H2O = H2O\n"
    "\n"
    "H2O = OH- + H+\n"
    "\t-analytic 293.29227 0.1360833 -10576.913 -123.73158 0 -6.996455e-5\n"
    "\t-gamma 3.5 0\n"
    "\t-dw 5.27e-9 548 0.52 1e-10\n"
    "\t-Vm -9.66 28.5 80 -22.9 1.89 0 1.09 0 0 1\n"
    "2 H2O = O2 + 4 H+ + 4 e-\n"
    "\t-log_k -86.08\n"
    "\t-delta_h 134.79 kcal\n"
    "\t-dw 2.35e-9\n"
    "\t-Vm 5.7889 6.3536 3.2528 -3.0417 -0.3943 # supcrt\n"
    "2 H+ + 2 e- = H2\n"
    "\t-log_k -3.15\n"
    "\t-delta_h -1.759 kcal\n"
    "\t-dw 5.13e-9\n"
    "\t-Vm 6.52 0.78 0.12 # supcrt\n"
    "END\n";

const char kInput[] =
    "SOLUTION 1\n"
    "  pH 7.0\n"
    "  temp 25.0\n"
    "SELECTED_OUTPUT\n"
    "  -reset false\n"
    "  -pH true\n"
    "  -temperature true\n"
    "END\n";

int failures = 0;

#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond);   \
      ++failures;                                                       \
    }                                                                   \
  } while (0)

void check_heading(IPhreeqc &iphreeqc, int col, const std::string &expected) {
  VAR v;
  VarInit(&v);
  CHECK(iphreeqc.GetSelectedOutputValue(0, col, &v) == VR_OK);
  CHECK(v.type == TT_STRING && expected == v.sVal);
  VarClear(&v);
}

void check_value(IPhreeqc &iphreeqc, int col, double expected) {
  VAR v;
  VarInit(&v);
  CHECK(iphreeqc.GetSelectedOutputValue(1, col, &v) == VR_OK);
  CHECK(v.type == TT_DOUBLE && std::fabs(v.dVal - expected) < 1e-9);
  VarClear(&v);
}

}  // namespace

int main() {
  {
    IPhreeqc iphreeqc;
    CHECK(iphreeqc.LoadDatabaseString(kMinimumDat) == 0);
    CHECK(iphreeqc.RunString(kInput) == 0);
    CHECK(iphreeqc.GetSelectedOutputRowCount() == 2);
    CHECK(iphreeqc.GetSelectedOutputColumnCount() == 2);
    check_heading(iphreeqc, 0, "pH");
    check_heading(iphreeqc, 1, "temp(C)");
    check_value(iphreeqc, 0, 7.0);
    check_value(iphreeqc, 1, 25.0);

#if defined(_WIN64)
    CHECK(std::string(IPhreeqc::GetVersionString()) == "3.9.0-17591-x64");
#else
    CHECK(std::string(IPhreeqc::GetVersionString()) == "3.9.0-17591");
#endif

    // RunString returns the number of errors.
    CHECK(iphreeqc.RunString("SOLUTION 1\n  pH abc\nEND\n") == 1);
    CHECK(std::string(iphreeqc.GetErrorString()).find("ERROR:") !=
          std::string::npos);
  }

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("iphreeqc C++ API: ok");
  return 0;
}
