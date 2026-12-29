/* Running native programs. The port does the work, and this closes the windows that the program
   leaves open. */
#include "box.h"
#include "../../decompile/native/run.h"

/* The name that the port's own has: build.py says how. */
result_t port_native_run(result_t *ended, const void *file, uint32_t length,
                         const struct program_request *request);

/* A program can run another. The windows of each are its own. */
result_t native_run(result_t *ended, const void *file, uint32_t length,
                    const struct program_request *request)
{
    const uint32_t windows_of_caller = window_library_begin();
    const result_t result = port_native_run(ended, file, length, request);

    window_library_end(windows_of_caller);
    return result;
}
