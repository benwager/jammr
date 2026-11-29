/* Headless self-test entry: --verify <dir> */
#include "verify_internal.h"

#include <stdio.h>

/*
 * How to add a check:
 *  1. Prefer verify_run_audio() for silent offline assertions (rms / flags).
 *  2. Prefer verify_run_screenshots() for BMP gallery frames.
 *  3. Use verify_set_* helpers so AppState and Engine stay aligned.
 *  4. CHECK(cond, "fmt...", ...) increments *failures and prints PASS/FAIL.
 */

int run_verification(SDL_Renderer *ren, AppState *app, const char *dir) {
    int failures = 0;
    verify_run_audio(ren, app, dir, &failures);
    verify_run_screenshots(ren, app, dir, &failures);
    printf("[VERIFY] %s (%d failures) -> %s\n", failures ? "FAILED" : "ALL PASSED", failures, dir);
    return failures ? 2 : 0;
}
