/* OpenCV for Cabin: writes the sources upstream's CMake build generates, the
 * OpenCL kernels as C++ strings (cmake/cl2cpp.cmake) and the font that
 * putText draws with as an array (ocv_blob2hdr). */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *root, *out;
static FILE *result;

static const struct {
    const char *module, *name;
} kernels[] = {
    {"core", "arithm"},
    {"core", "convert"},
    {"core", "copymakeborder"},
    {"core", "copyset"},
    {"core", "cvtclr_dx"},
    {"core", "fft"},
    {"core", "finitemask"},
    {"core", "flip"},
    {"core", "gemm"},
    {"core", "inrange"},
    {"core", "intel_gemm"},
    {"core", "lut"},
    {"core", "meanstddev"},
    {"core", "minmaxloc"},
    {"core", "mixchannels"},
    {"core", "mulspectrums"},
    {"core", "normalize"},
    {"core", "reduce"},
    {"core", "reduce2"},
    {"core", "repeat"},
    {"core", "set_identity"},
    {"core", "split_merge"},
    {"core", "transpose"},
    {"geometry", "moments"},
    {"imgproc", "accumulate"},
    {"imgproc", "bilateral"},
    {"imgproc", "blend_linear"},
    {"imgproc", "boxFilter"},
    {"imgproc", "boxFilter3x3"},
    {"imgproc", "calc_back_project"},
    {"imgproc", "canny"},
    {"imgproc", "clahe"},
    {"imgproc", "color_hsv"},
    {"imgproc", "color_lab"},
    {"imgproc", "color_rgb"},
    {"imgproc", "color_yuv"},
    {"imgproc", "corner"},
    {"imgproc", "covardata"},
    {"imgproc", "filter2D"},
    {"imgproc", "filter2DSmall"},
    {"imgproc", "filterSepCol"},
    {"imgproc", "filterSepRow"},
    {"imgproc", "filterSep_singlePass"},
    {"imgproc", "filterSmall"},
    {"imgproc", "gaussianBlur3x3"},
    {"imgproc", "gaussianBlur5x5"},
    {"imgproc", "histogram"},
    {"imgproc", "hough_lines"},
    {"imgproc", "integral_sum"},
    {"imgproc", "laplacian3"},
    {"imgproc", "laplacian5"},
    {"imgproc", "match_template"},
    {"imgproc", "medianFilter"},
    {"imgproc", "morph"},
    {"imgproc", "morph3x3"},
    {"imgproc", "precornerdetect"},
    {"imgproc", "pyr_down"},
    {"imgproc", "pyr_up"},
    {"imgproc", "pyramid_up"},
    {"imgproc", "remap"},
    {"imgproc", "resize"},
    {"imgproc", "sepFilter3x3"},
    {"imgproc", "threshold"},
    {"imgproc", "threshold_mask"},
    {"imgproc", "warp_affine"},
    {"imgproc", "warp_perspective"},
    {"imgproc", "warp_transform"},
    {"features", "brute_force_match"},
    {"features", "fast"},
    {"features", "gftt"},
    {"features", "orb"},
    {"features", "sift"},
    {"stereo", "stereobm"},
    {"video", "bgfg_knn"},
    {"video", "bgfg_mog2"},
    {"video", "dis_flow"},
    {"video", "optical_flow_farneback"},
    {"video", "pyrlk"},
    {"photo", "nlmeans"},
    {"stitching", "multibandblend"},
    {"stitching", "warpers"},
};

static void fail(const char *what) {
    fprintf(stderr, "opencv: %s\n", what);
    exit(1);
}

static const char *need(const char *name) {
    const char *value = getenv(name);
    if (!value || !*value) fail(name);
    return value;
}

static FILE *open_file(const char *dir, const char *file, const char *mode) {
    char path[4096];
    FILE *stream;
    snprintf(path, sizeof path, "%s/%s", dir, file);
    if (!(stream = fopen(path, mode))) fail(path);
    return stream;
}

static void close_file(FILE *stream) {
    if (ferror(stream) || fclose(stream) != 0) fail("cannot read or write a file");
}

/* Writes one kernel file as a string literal per line, and a hash of it
 * (FNV-1a), which OpenCV names the kernel's file in its on-disk cache after. */
static void write_kernel(FILE *cpp, const char *module, const char *name) {
    char file[256];
    FILE *cl;
    unsigned long long hash = 14695981039346656037ull;
    int c, start = 1;
    snprintf(file, sizeof file, "modules/%s/src/opencl/%s.cl", module, name);
    cl = open_file(root, file, "rb");
    fprintf(cpp, "struct cv::ocl::internal::ProgramEntry %s_oclsrc = {moduleName, \"%s\",\n", name, name);
    while ((c = getc(cl)) != EOF) {
        if (c == '\r') continue;
        hash = (hash ^ (unsigned)c) * 1099511628211ull;
        if (start) putc('"', cpp);
        start = c == '\n';
        if (start) {
            fputs("\\n\"\n", cpp);
        } else {
            if (c == '"' || c == '\\') putc('\\', cpp);
            putc(c, cpp);
        }
    }
    if (!start) fputs("\\n\"\n", cpp);
    fprintf(cpp, ", \"%016llx\", NULL};\n", hash);
    close_file(cl);
}

static void write_kernels(size_t first, size_t last) {
    const char *module = kernels[first].module;
    char file[128];
    FILE *cpp, *hpp;
    size_t i;
    snprintf(file, sizeof file, "opencl_kernels_%s.hpp", module);
    hpp = open_file(out, file, "w");
    fputs("#include \"opencv2/core/ocl.hpp\"\n#include \"opencv2/core/ocl_genbase.hpp\"\n"
          "#include \"opencv2/core/opencl/ocl_defs.hpp\"\n", hpp);
    fprintf(hpp, "namespace cv { namespace ocl { namespace %s {\n", module);
    for (i = first; i < last; i++)
        fprintf(hpp, "extern struct cv::ocl::internal::ProgramEntry %s_oclsrc;\n", kernels[i].name);
    fputs("}}}\n", hpp);
    close_file(hpp);

    snprintf(file, sizeof file, "opencl_kernels_%s.cpp", module);
    cpp = open_file(out, file, "w");
    fprintf(cpp, "#include \"opencv2/core.hpp\"\n#include \"opencl_kernels_%s.hpp\"\n", module);
    fprintf(cpp, "namespace cv { namespace ocl { namespace %s {\n", module);
    fprintf(cpp, "static const char* const moduleName = \"%s\";\n", module);
    for (i = first; i < last; i++) write_kernel(cpp, module, kernels[i].name);
    fputs("}}}\n", cpp);
    close_file(cpp);

    fprintf(result, "include-dir opencv_%s %s\nsource opencv_%s %s/%s\n", module, out, module, out, file);
    fprintf(result, "rerun-if-changed %s/modules/%s/src/opencl\n", root, module);
}

static void write_font(void) {
    FILE *font = open_file(root, "modules/imgproc/fonts/Rubik.ttf.gz", "rb");
    FILE *header = open_file(out, "builtin_font_sans.h", "w");
    int c, column = 0;
    fputs("static const unsigned char OcvBuiltinFontSans[] = {\n", header);
    while ((c = getc(font)) != EOF) fprintf(header, "%d,%s", c, ++column % 24 ? "" : "\n");
    fputs("};\n", header);
    close_file(header);
    close_file(font);
    fprintf(result, "rerun-if-changed %s/modules/imgproc/fonts/Rubik.ttf.gz\n", root);
}

int main(void) {
    const size_t count = sizeof kernels / sizeof *kernels;
    size_t first = 0, i;
    root = need("CABIN_MANIFEST_DIR");
    out = need("CABIN_OUT_DIR");
    if (!(result = fopen(need("CABIN_RESULT_FILE"), "w"))) fail("cannot write the result");
    for (i = 1; i <= count; i++) {
        if (i < count && strcmp(kernels[i].module, kernels[first].module) == 0) continue;
        write_kernels(first, i);
        first = i;
    }
    write_font();
    close_file(result);
    return 0;
}
