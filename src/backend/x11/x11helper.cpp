#include <X11/Xlib.h>

extern "C" {
    unsigned long x11StringToKeysym(const char* str) {
        return XStringToKeysym(str);
    }
}
