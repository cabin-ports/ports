/* The C consumer: iqa_mse on 1x1 and 2x2 images (exact values from
   upstream's test_mse.c), iqa_psnr, iqa_ssim and iqa_ms_ssim of an image against
   itself and against its inverse. */
#include <iqa.h>

#include <math.h>
#include <stdio.h>

static int ok = 1;

static void check(int pass, const char *what) {
    if (!pass) {
        fprintf(stderr, "FAIL: %s\n", what);
        ok = 0;
    }
}

int main(void) {
    unsigned char a1[1] = {128}, b1[1] = {136};
    unsigned char a2[4] = {0, 128, 192, 255}, b2[4] = {0, 128, 179, 255};
    unsigned char img[16 * 16], inv[16 * 16];
    static unsigned char big[176 * 176];
    int i;

    check(iqa_mse(a1, a1, 1, 1, 1) == 0.0f, "mse 1x1 identical");
    check(iqa_mse(a1, b1, 1, 1, 1) == 64.0f, "mse 1x1 differs by 8");
    check(iqa_mse(a2, a2, 2, 2, 2) == 0.0f, "mse 2x2 identical");
    check(iqa_mse(a2, b2, 2, 2, 2) == 42.25f, "mse 2x2 differs by 13 in one pixel");

    /* 10 * log10(255^2 / MSE) */
    check(fabs(iqa_psnr(a1, b1, 1, 1, 1) - 30.0690) < 1e-3, "psnr of mse 64");
    check(fabs(iqa_psnr(a2, b2, 2, 2, 2) - 31.8725) < 1e-3, "psnr of mse 42.25");

    for (i = 0; i < 16 * 16; i++) {
        img[i] = (unsigned char)((i % 16) * 9 + (i / 16) * 7);
        inv[i] = (unsigned char)(255 - img[i]);
    }
    check(fabs(iqa_ssim(img, img, 16, 16, 16, 1, 0) - 1.0) < 1e-5, "ssim of an image with itself");
    check(iqa_ssim(img, inv, 16, 16, 16, 1, 0) < 0.5, "ssim of an image with its inverse");

    /* MS-SSIM needs at least 2^4 * 11 pixels per side; this also runs decimate. */
    for (i = 0; i < 176 * 176; i++) big[i] = (unsigned char)((i % 176) * 3 + (i / 176) * 5 + (i % 7) * 11);
    check(fabs(iqa_ms_ssim(big, big, 176, 176, 176, 0) - 1.0) < 1e-4, "ms-ssim of an image with itself");

    if (ok) puts("ok");
    return ok ? 0 : 1;
}
