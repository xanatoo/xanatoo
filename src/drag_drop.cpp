// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// XDND drag source (https://www.freedesktop.org/wiki/Specifications/XDND/)
// and a small receiver addition on top of SDL's own XDND target: drops that
// offer application/x-xanatoo-address are read in that type. Xlib functions
// resolve against the libX11 SDL already loaded (as in platform.cpp), so the
// binary does not link libX11; only its headers are needed for the types.

#include "xanatoo/drag_drop.hpp"

#include <utility>

#if XANATOO_X11_DND
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <dlfcn.h>

#include <algorithm>
#include <cstring>
#endif

namespace xanatoo::dnd {

namespace {
bool g_self_only_active = false;
SDL_Window* g_window = nullptr;

// Without XDND: inside our own window or nowhere.
Over self_or_nowhere() {
  if (!g_window) return Over::Nowhere;
#if XANATOO_SDL3
  float gx = 0, gy = 0;
#else
  int gx = 0, gy = 0;
#endif
  SDL_GetGlobalMouseState(&gx, &gy);
  int wx = 0, wy = 0, ww = 0, wh = 0;
  SDL_GetWindowPosition(g_window, &wx, &wy);
  SDL_GetWindowSize(g_window, &ww, &wh);
  const float fx = static_cast<float>(gx), fy = static_cast<float>(gy);
  const bool inside = fx >= static_cast<float>(wx) &&
                      fy >= static_cast<float>(wy) &&
                      fx < static_cast<float>(wx + ww) &&
                      fy < static_cast<float>(wy + wh);
  return inside ? Over::Self : Over::Nowhere;
}
}  // namespace

#if XANATOO_X11_DND
namespace {

constexpr int kXdndVersion = 5;

struct Xlib {
  decltype(&::XInternAtom) InternAtom = nullptr;
  decltype(&::XGetWindowProperty) GetWindowProperty = nullptr;
  decltype(&::XChangeProperty) ChangeProperty = nullptr;
  decltype(&::XFree) Free = nullptr;
  decltype(&::XSendEvent) SendEvent = nullptr;
  decltype(&::XFlush) Flush = nullptr;
  decltype(&::XSync) Sync = nullptr;
  decltype(&::XTranslateCoordinates) TranslateCoordinates = nullptr;
  decltype(&::XQueryPointer) QueryPointer = nullptr;
  decltype(&::XSetSelectionOwner) SetSelectionOwner = nullptr;
  decltype(&::XGetSelectionOwner) GetSelectionOwner = nullptr;
  decltype(&::XConvertSelection) ConvertSelection = nullptr;
  decltype(&::XDefaultRootWindow) RootOf = nullptr;
  decltype(&::XSetErrorHandler) SetErrorHandler = nullptr;
};

struct State {
  Xlib x;
  Display* dpy = nullptr;
  SDL_Window* sdl_window = nullptr;
  Window win = None;
  Window root = None;
  Atom aware = None, proxy = None, enter = None, position = None,
       status = None, leave = None, drop = None, finished = None,
       selection = None, type_list = None, action_copy = None,
       targets = None, xanatoo = None, incoming = None;
  std::vector<Atom> types;  // drag_mime_types(), same order
  Time time = CurrentTime;  // last server time seen

  // Source side.
  bool active = false;
  DragPayload payload;  // kept after the drop: the target reads it later
  Window target = None;  // XdndAware window under the pointer
  Window target_to = None;  // where messages go (its XdndProxy or itself)
  int version = 0;
  bool waiting_status = false, position_pending = false, accepted = false,
       answered = false,
       drop_pending = false;
  int root_x = 0, root_y = 0;

  // Receiver side (on top of SDL's).
  Window rx_source = None;
  bool rx_xanatoo = false;
  bool rx_waiting = false;
  int rx_root_x = 0, rx_root_y = 0;
  std::vector<AddressDrop> drops;
};

State* g = nullptr;

int ignore_x_errors(Display*, XErrorEvent*) { return 0; }

// Foreign windows may vanish between our calls: their errors must not reach
// SDL's handler (which exits).
template <typename F>
auto guarded(F&& f) {
  auto prev = g->x.SetErrorHandler(ignore_x_errors);
  auto r = f();
  g->x.Sync(g->dpy, False);
  g->x.SetErrorHandler(prev);
  return r;
}

// The window's 32-bit property `prop` of type `type`, empty when it has none.
std::vector<long> window_property(Window w, Atom prop, Atom type) {
  std::vector<long> out;
  Atom actual = None;
  int format = 0;
  unsigned long n = 0, rest = 0;
  unsigned char* data = nullptr;
  if (g->x.GetWindowProperty(g->dpy, w, prop, 0, 1024, False, type, &actual,
                             &format, &n, &rest, &data) == Success &&
      data && actual == type && format == 32) {
    const long* v = reinterpret_cast<const long*>(data);
    out.assign(v, v + n);
  }
  if (data) g->x.Free(data);
  return out;
}

void send_client(Window to, Window about, Atom type, long l0, long l1 = 0,
                 long l2 = 0, long l3 = 0, long l4 = 0) {
  XEvent e{};
  e.xclient.type = ClientMessage;
  e.xclient.display = g->dpy;
  e.xclient.window = about;
  e.xclient.message_type = type;
  e.xclient.format = 32;
  e.xclient.data.l[0] = l0;
  e.xclient.data.l[1] = l1;
  e.xclient.data.l[2] = l2;
  e.xclient.data.l[3] = l3;
  e.xclient.data.l[4] = l4;
  guarded([&] {
    return g->x.SendEvent(g->dpy, to, False, NoEventMask, &e);
  });
}

void send_position() {
  send_client(g->target_to, g->target, g->position, static_cast<long>(g->win), 0,
              (static_cast<long>(g->root_x) << 16) | (g->root_y & 0xffff),
              static_cast<long>(g->time), static_cast<long>(g->action_copy));
  g->waiting_status = true;
  g->position_pending = false;
}

void send_leave() {
  if (g->target == None) return;
  send_client(g->target_to, g->target, g->leave, static_cast<long>(g->win));
  g->target = g->target_to = None;
  g->waiting_status = g->position_pending = g->accepted = false;
  g->answered = false;
}

void send_drop() {
  send_client(g->target_to, g->target, g->drop, static_cast<long>(g->win), 0,
              static_cast<long>(g->time));
  g->target = g->target_to = None;
  g->waiting_status = g->position_pending = g->accepted = false;
  g->answered = false;
}

// The XdndAware window under the root point, our own window included; None
// when there is none. `self` is set when the path passes our window.
Window find_target(int rx, int ry, bool& self, int& version, Window& to) {
  self = false;
  return guarded([&]() -> Window {
    Window w = g->root;
    for (int depth = 0; depth < 32; ++depth) {
      int x = 0, y = 0;
      Window child = None;
      if (!g->x.TranslateCoordinates(g->dpy, g->root, w, rx, ry, &x, &y,
                                     &child) ||
          child == None)
        return None;
      w = child;
      if (w == g->win) {
        self = true;
        return w;
      }
      const auto v = window_property(w, g->aware, XA_ATOM);
      if (!v.empty()) {
        version = std::min(static_cast<int>(v[0]), kXdndVersion);
        to = w;
        const auto p = window_property(w, g->proxy, XA_WINDOW);
        if (!p.empty() && p[0] != None) to = static_cast<Window>(p[0]);
        return w;
      }
    }
    return None;
  });
}

void answer_selection_request(const XSelectionRequestEvent& req) {
  XEvent reply{};
  reply.xselection.type = SelectionNotify;
  reply.xselection.display = req.display;
  reply.xselection.requestor = req.requestor;
  reply.xselection.selection = req.selection;
  reply.xselection.target = req.target;
  reply.xselection.time = req.time;
  reply.xselection.property = None;
  const Atom prop = req.property != None ? req.property : req.target;
  guarded([&] {
    if (req.target == g->targets) {
      std::vector<Atom> list = g->types;
      list.push_back(g->targets);
      g->x.ChangeProperty(g->dpy, req.requestor, prop, XA_ATOM, 32,
                          PropModeReplace,
                          reinterpret_cast<const unsigned char*>(list.data()),
                          static_cast<int>(list.size()));
      reply.xselection.property = prop;
    } else if (const auto it =
                   std::find(g->types.begin(), g->types.end(), req.target);
               it != g->types.end()) {
      const std::string data = drag_data(
          g->payload, drag_mime_types()[static_cast<size_t>(it - g->types.begin())]);
      const Atom type = drag_mime_types()[static_cast<size_t>(
                            it - g->types.begin())] == "STRING"
                            ? XA_STRING : req.target;
      g->x.ChangeProperty(g->dpy, req.requestor, prop, type, 8,
                          PropModeReplace,
                          reinterpret_cast<const unsigned char*>(data.data()),
                          static_cast<int>(data.size()));
      reply.xselection.property = prop;
    }
    return g->x.SendEvent(g->dpy, req.requestor, False, NoEventMask, &reply);
  });
}

void note_time(const XEvent& e) {
  switch (e.type) {
    case KeyPress:
    case KeyRelease: g->time = e.xkey.time; break;
    case ButtonPress:
    case ButtonRelease: g->time = e.xbutton.time; break;
    case MotionNotify: g->time = e.xmotion.time; break;
    case PropertyNotify: g->time = e.xproperty.time; break;
    default: break;
  }
}

// Source: the target's answers. False: the event was ours.
bool source_message(const XClientMessageEvent& m) {
  if (m.message_type == g->status) {
    if (static_cast<Window>(m.data.l[0]) != g->target) return false;
    g->accepted = (m.data.l[1] & 1) != 0;
    g->answered = true;
    g->waiting_status = false;
    if (g->drop_pending) {
      g->drop_pending = false;
      if (g->accepted) send_drop();
      else send_leave();
    } else if (g->position_pending) {
      send_position();
    }
    g->x.Flush(g->dpy);
    return false;
  }
  if (m.message_type == g->finished) return false;
  return true;
}

// Receiver: a drop that offers our address type is read in that type.
bool receiver_message(XEvent& e) {
  const XClientMessageEvent& m = e.xclient;
  if (m.message_type == g->enter) {
    g->rx_source = static_cast<Window>(m.data.l[0]);
    std::vector<long> types;
    if (m.data.l[1] & 1)
      types = guarded([&] {
        return window_property(g->rx_source, g->type_list, XA_ATOM);
      });
    else
      types.assign(m.data.l + 2, m.data.l + 5);
    g->rx_xanatoo = std::find(types.begin(), types.end(),
                              static_cast<long>(g->xanatoo)) != types.end();
    return true;
  }
  if (m.message_type == g->position) {
    g->rx_root_x = static_cast<int>((m.data.l[2] >> 16) & 0xffff);
    g->rx_root_y = static_cast<int>(m.data.l[2] & 0xffff);
    return true;
  }
  if (m.message_type == g->leave) {
    g->rx_xanatoo = false;
    return true;
  }
  if (m.message_type == g->drop && g->rx_xanatoo &&
      static_cast<Window>(m.data.l[0]) == g->rx_source) {
    g->x.ConvertSelection(g->dpy, g->selection, g->xanatoo, g->incoming,
                          g->win, static_cast<Time>(m.data.l[2]));
    g->rx_waiting = true;
    g->rx_xanatoo = false;
    // SDL sees the drag leave (its drop-complete) and requests nothing.
    e.xclient.message_type = g->leave;
    return true;
  }
  return true;
}

void receive_address(const XSelectionEvent& s) {
  g->rx_waiting = false;
  std::string address;
  if (s.property != None) {
    Atom actual = None;
    int format = 0;
    unsigned long n = 0, rest = 0;
    unsigned char* data = nullptr;
    if (g->x.GetWindowProperty(g->dpy, g->win, g->incoming, 0, 1 << 16, True,
                               AnyPropertyType, &actual, &format, &n, &rest,
                               &data) == Success &&
        data && format == 8)
      address.assign(reinterpret_cast<const char*>(data), n);
    if (data) g->x.Free(data);
  }
  if (const size_t nl = address.find_first_of("\r\n"); nl != std::string::npos)
    address.resize(nl);
  const bool ok = !address.empty();
  if (ok) {
    int x = 0, y = 0;
    Window child = None;
    g->x.TranslateCoordinates(g->dpy, g->root, g->win, g->rx_root_x,
                              g->rx_root_y, &x, &y, &child);
    g->drops.push_back({std::move(address), static_cast<float>(x),
                        static_cast<float>(y)});
  }
  send_client(g->rx_source, g->rx_source, g->finished,
              static_cast<long>(g->win), ok ? 1 : 0,
              ok ? static_cast<long>(g->action_copy) : 0);
  g->x.Flush(g->dpy);
}

bool SDLCALL x11_hook(void*, XEvent* e) {
  if (!g || !e) return true;
  note_time(*e);
  switch (e->type) {
    case SelectionRequest:
      if (e->xselectionrequest.selection != g->selection) return true;
      answer_selection_request(e->xselectionrequest);
      return false;
    case SelectionClear:
      return e->xselectionclear.selection != g->selection;
    case SelectionNotify:
      if (e->xselection.requestor == g->win && g->rx_waiting &&
          e->xselection.target == g->xanatoo) {
        receive_address(e->xselection);
        return false;
      }
      return true;
    case ClientMessage:
      if (e->xclient.window != g->win) return true;
      if (!source_message(e->xclient)) return false;
      return receiver_message(*e);
    default:
      return true;
  }
}

template <typename T>
bool load(void* lib, T& fn, const char* name) {
  fn = reinterpret_cast<T>(dlsym(lib, name));
  return fn != nullptr;
}

}  // namespace

void init(SDL_Window* window) {
  g_window = window;
  if (g || !window) return;
  const char* driver = SDL_GetCurrentVideoDriver();
  if (!driver || std::strcmp(driver, "x11") != 0) return;
  const SDL_PropertiesID props = SDL_GetWindowProperties(window);
  auto* dpy = static_cast<Display*>(SDL_GetPointerProperty(
      props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr));
  const auto win = static_cast<Window>(
      SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
  if (!dpy || !win) return;
  // Only the copy SDL loaded: never a second libX11.
  void* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_NOLOAD);
  if (!lib) return;
  Xlib x;
  const bool ok =
      load(lib, x.InternAtom, "XInternAtom") &&
      load(lib, x.GetWindowProperty, "XGetWindowProperty") &&
      load(lib, x.ChangeProperty, "XChangeProperty") &&
      load(lib, x.Free, "XFree") && load(lib, x.SendEvent, "XSendEvent") &&
      load(lib, x.Flush, "XFlush") && load(lib, x.Sync, "XSync") &&
      load(lib, x.TranslateCoordinates, "XTranslateCoordinates") &&
      load(lib, x.QueryPointer, "XQueryPointer") &&
      load(lib, x.SetSelectionOwner, "XSetSelectionOwner") &&
      load(lib, x.GetSelectionOwner, "XGetSelectionOwner") &&
      load(lib, x.ConvertSelection, "XConvertSelection") &&
      load(lib, x.RootOf, "XDefaultRootWindow") &&
      load(lib, x.SetErrorHandler, "XSetErrorHandler");
  dlclose(lib);  // NOLOAD handle: libX11 itself stays loaded
  if (!ok) return;
  g = new State;
  g->sdl_window = window;
  g->x = x;
  g->dpy = dpy;
  g->win = win;
  g->root = x.RootOf(dpy);
  auto atom = [&](const char* name) { return x.InternAtom(dpy, name, False); };
  g->aware = atom("XdndAware");
  g->proxy = atom("XdndProxy");
  g->enter = atom("XdndEnter");
  g->position = atom("XdndPosition");
  g->status = atom("XdndStatus");
  g->leave = atom("XdndLeave");
  g->drop = atom("XdndDrop");
  g->finished = atom("XdndFinished");
  g->selection = atom("XdndSelection");
  g->type_list = atom("XdndTypeList");
  g->action_copy = atom("XdndActionCopy");
  g->targets = atom("TARGETS");
  g->xanatoo = atom(std::string(kXanatooAddressMime).c_str());
  g->incoming = atom("_XANATOO_DND_ADDRESS");
  for (std::string_view m : drag_mime_types())
    g->types.push_back(atom(std::string(m).c_str()));
  // SDL marks the window XdndAware itself (as a drop target).
  SDL_SetX11EventHook(x11_hook, nullptr);
}

bool can_leave_window() { return g != nullptr; }

void begin(DragPayload payload) {
  if (!g) {
    g_self_only_active = true;
    return;
  }
  send_leave();
  g->drop_pending = false;
  g->payload = std::move(payload);
  g->active = true;
  // SDL may have recreated the X11 window since init.
  if (const auto win = static_cast<Window>(SDL_GetNumberProperty(
          SDL_GetWindowProperties(g->sdl_window),
          SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)))
    g->win = win;
  g->x.SetSelectionOwner(g->dpy, g->selection, g->win, g->time);
  g->x.ChangeProperty(g->dpy, g->win, g->type_list, XA_ATOM, 32,
                      PropModeReplace,
                      reinterpret_cast<const unsigned char*>(g->types.data()),
                      static_cast<int>(g->types.size()));
  g->x.Flush(g->dpy);
}

Over motion() {
  if (!g) return g_self_only_active ? self_or_nowhere() : Over::Nowhere;
  if (!g->active) return Over::Nowhere;
  Window root_ret = None, child = None;
  int rx = 0, ry = 0, wx = 0, wy = 0;
  unsigned int mask = 0;
  if (!g->x.QueryPointer(g->dpy, g->root, &root_ret, &child, &rx, &ry, &wx,
                         &wy, &mask))
    return Over::Nowhere;
  g->root_x = rx;
  g->root_y = ry;
  bool self = false;
  int version = 0;
  Window to = None;
  const Window target = find_target(rx, ry, self, version, to);
  if (self || target != g->target) send_leave();
  if (self) {
    g->x.Flush(g->dpy);
    return Over::Self;
  }
  if (target == None) {
    g->x.Flush(g->dpy);
    return Over::Nowhere;
  }
  if (g->target == None) {
    g->target = target;
    g->target_to = to;
    g->version = version;
    const size_t n = g->types.size();
    send_client(to, target, g->enter, static_cast<long>(g->win),
                (static_cast<long>(version) << 24) | (n > 3 ? 1 : 0),
                n > 0 ? static_cast<long>(g->types[0]) : 0,
                n > 1 ? static_cast<long>(g->types[1]) : 0,
                n > 2 ? static_cast<long>(g->types[2]) : 0);
  }
  // One position at a time: the next goes out when the status comes back.
  if (g->waiting_status) g->position_pending = true;
  else send_position();
  g->x.Flush(g->dpy);
  return Over::Other;
}

Over release() {
  if (!g) {
    const Over over = g_self_only_active ? self_or_nowhere() : Over::Nowhere;
    g_self_only_active = false;
    return over;
  }
  if (!g->active) return Over::Nowhere;
  const Over over = motion();
  g->active = false;
  if (over != Over::Other) return over;
  if (g->waiting_status) {
    g->drop_pending = true;  // drop or leave once the status says
  } else if (g->accepted) {
    send_drop();
  } else {
    send_leave();
    g->x.Flush(g->dpy);
    return Over::Nowhere;
  }
  g->x.Flush(g->dpy);
  return Over::Other;
}

Accept target_accepts() {
  if (!g || !g->active || g->target == None || !g->answered)
    return Accept::Unknown;
  return g->accepted ? Accept::Yes : Accept::No;
}

void cancel() {
  g_self_only_active = false;
  if (!g) return;
  g->active = false;
  g->drop_pending = false;
  send_leave();
  g->x.Flush(g->dpy);
}

std::vector<AddressDrop> take_address_drops() {
  if (!g) return {};
  return std::exchange(g->drops, {});
}

#else  // no XDND: drags stay inside the window

void init(SDL_Window* window) { g_window = window; }
bool can_leave_window() { return false; }
void begin(DragPayload) { g_self_only_active = true; }
Over motion() {
  return g_self_only_active ? self_or_nowhere() : Over::Nowhere;
}
Over release() {
  const Over over = motion();
  g_self_only_active = false;
  return over;
}
Accept target_accepts() { return Accept::Unknown; }
void cancel() { g_self_only_active = false; }
std::vector<AddressDrop> take_address_drops() { return {}; }

#endif

}  // namespace xanatoo::dnd
