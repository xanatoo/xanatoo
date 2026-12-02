<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com> -->

# SDL3 X11: XI_BadDevice exits the app when an input device vanishes

- **Component:** SDL 3.4.16, X11 video driver, XInput2 (pen support)
- **Found:** 2026-12-02
- **Status:** not filed upstream; not yet checked against SDL newer than
  3.4.16
- **xanatoo workaround:** `platform_window_ready()` in `src/platform.cpp`
  (commit `d3f1de9`)

## Summary

An SDL3 application on X11 can be killed by an X protocol error when input
devices are added and removed quickly, for example when a USB hub with
input devices is powered on or off. SDL queries a newly added device after
it receives the XInput2 hierarchy event. When the device is already gone by
then, the server answers with `XI_BadDevice`. SDL installs no error handler
around this request, so Xlib's default handler prints the error and calls
`exit()`.

## Observed output

```
X Error of failed request:  XI_BadDevice (invalid Device parameter)
  Major opcode of failed request:  131 (XInputExtension)
  Minor opcode of failed request:  48 ()
  Device id in failed request: 0xc
  Serial number of failed request:  83350
  Current serial number in output stream:  83350
```

Minor opcode 48 is `X_XIQueryDevice`.

## Cause

`src/video/x11/SDL_x11xinput2.c`, the `XI_HierarchyChanged` handling
(line 490 in 3.4.16), calls

```c
X11_MaybeAddPenByDeviceID(_this, hierev->info[i].deviceid);
```

for added or enabled devices. `X11_MaybeAddPenByDeviceID()` in
`src/video/x11/SDL_x11pen.c` (line 306) calls

```c
X11_XIQueryDevice(data->display, deviceid, &num_device_info);
```

Between the hierarchy event and this request the device may already have
been removed. The `NULL` return is handled, but the X error is not: it
reaches whatever error handler the process has, which by default is
Xlib's `_XDefaultError` (exit).

`xinput2_get_device_info()` in the same file (line 408, raw motion
events) has the same pattern with a device id taken from an event, and
can hit the same race.

## Reproduction

1. Run any SDL3 program on X11 (XInput2 available, SDL's pen support
   initialised; the default).
2. Repeatedly plug and unplug input devices, or power-cycle a USB hub with
   a keyboard / mouse / gamepad attached.
3. Sooner or later the program exits with the error above.

The error path itself can be triggered deterministically from a debugger
by calling `XIQueryDevice(display, <unused device id>, &n)` followed by
`XSync(display, False)` inside an SDL3 program.

## Suggested fix

Wrap the `XIQueryDevice` calls whose device id comes from an event in a
temporary error handler, as SDL already does elsewhere
(`X11_CatchAnyError` in `SDL_x11window.c`, `X11_GL_ErrorHandler`):

```c
X11_XSync(display, False);
prev = X11_XSetErrorHandler(X11_CatchAnyError);
info = X11_XIQueryDevice(display, deviceid, &n);
X11_XSync(display, False);
X11_XSetErrorHandler(prev);
```

and treat an error like a `NULL` result (device gone, nothing to add).

## xanatoo workaround

Once the window exists, xanatoo installs a process-wide Xlib error handler
that drops errors whose request is the XInput major opcode and whose code
is XInput's first error + `XI_BadDevice`; all other errors chain to the
previous handler. `XSetErrorHandler` and `XQueryExtension` are resolved
with `dlopen("libX11.so.6", RTLD_NOLOAD)` from SDL's copy, so xanatoo needs
no X11 headers or link. Remove it once the SDL version xanatoo builds
against handles the error itself.
