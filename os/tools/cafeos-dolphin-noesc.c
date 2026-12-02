#define _GNU_SOURCE
#include <dlfcn.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>

KeySym XLookupKeysym(XKeyEvent *key_event, int index) {
    static KeySym (*real_fn)(XKeyEvent *, int) = NULL;
    if (!real_fn) {
        real_fn = (KeySym (*)(XKeyEvent *, int))dlsym(RTLD_NEXT, "XLookupKeysym");
    }
    KeySym ks = real_fn ? real_fn(key_event, index) : NoSymbol;
    if (ks == XK_Escape) {
        return NoSymbol;
    }
    return ks;
}
