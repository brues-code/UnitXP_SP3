// The implementation of stb_image_write, from the external/stb submodule, which screenshot.cpp writes
// its PNG and JPEG files with. STBIW_WINDOWS_UTF8 makes it take UTF-8 file names.

#define STBIW_WINDOWS_UTF8
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include <stb_image_write.h>
