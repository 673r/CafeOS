#define _GNU_SOURCE
#include <dlfcn.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>

static void hide_window_cursor(Display *dpy, Window w) {
    if (!dpy || !w) return;
    static const char zero_bits[1] = {0};
    Pixmap bm = XCreateBitmapFromData(dpy, w, zero_bits, 1, 1);
    if (!bm) return;
    XColor black = {0};
    Cursor cur = XCreatePixmapCursor(dpy, bm, bm, &black, &black, 0, 0);
    XDefineCursor(dpy, w, cur);
    XDefineCursor(dpy, DefaultRootWindow(dpy), cur);
    XFreeCursor(dpy, cur);
    XFreePixmap(dpy, bm);
}

int XMapWindow(Display *dpy, Window w) {
    static int (*real_fn)(Display *, Window) = NULL;
    if (!real_fn) {
        real_fn = (int (*)(Display *, Window))dlsym(RTLD_NEXT, "XMapWindow");
    }
    int rc = real_fn ? real_fn(dpy, w) : 0;
    hide_window_cursor(dpy, w);
    return rc;
}

int XMapRaised(Display *dpy, Window w) {
    static int (*real_fn)(Display *, Window) = NULL;
    if (!real_fn) {
        real_fn = (int (*)(Display *, Window))dlsym(RTLD_NEXT, "XMapRaised");
    }
    int rc = real_fn ? real_fn(dpy, w) : 0;
    hide_window_cursor(dpy, w);
    return rc;
}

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
