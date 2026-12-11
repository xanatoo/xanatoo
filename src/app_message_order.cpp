// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Message order (message_order.hpp, docs/dev/CONTENT.md "Message order"):
// the order a reader picks for a service — on the service strip, the
// thread's context menu or View → Message Order — is remembered per service
// in view.conf and applied to each page of it as it loads, and at once to
// the pages of it that are open. Only foreign pages are reordered: they are
// not saved anywhere, so rearranging their Thread children changes nothing
// but the view.

#include "xanatoo/app.hpp"

#include <string>
#include <vector>

namespace xanatoo::app {

xanatoo::MessageOrder message_order_for(const App& app, std::string_view path) {
  const auto& orders = app.view_settings.message_orders;
  const auto it = orders.find(xanatoo::message_order_key(path));
  return it == orders.end() ? xanatoo::MessageOrder::Source : it->second;
}

const xanatoo::MessageOrderSupport& message_order_support(App& app, DocBuffer& b) {
  (void)app;
  if (b.order_gen != b.doc_gen + 1) {
    b.order_support = b.placeholder || !is_foreign_path(b.path)
                          ? xanatoo::MessageOrderSupport{}
                          : xanatoo::message_order_support(b.doc);
    b.order_gen = b.doc_gen + 1;
  }
  return b.order_support;
}

uint8_t message_order_bits(App& app, DocBuffer& b) {
  const auto& s = message_order_support(app, b);
  uint8_t bits = 0;
  for (const auto o : xanatoo::kMessageOrders)
    if (s.allows(o)) bits |= static_cast<uint8_t>(1u << static_cast<unsigned>(o));
  return bits;
}

void order_new_page(App& app, DocBuffer& b) {
  b.order_gen = 0;
  if (!is_foreign_path(b.path)) return;
  const xanatoo::MessageOrder order = message_order_for(app, b.path);
  // A client builds its threads in the served order already.
  if (order != xanatoo::MessageOrder::Source)
    xanatoo::apply_message_order(b.doc, order);
}

void set_message_order(App& app, std::string_view name) {
  const auto order = xanatoo::message_order_from(name);
  DocBuffer* b = find_buf(app, focused_pane(app).buf);
  if (!order || !b) return;
  if (!message_order_support(app, *b).allows(*order)) {
    flash_status(app, "This page has no messages to put in that order");
    return;
  }
  const std::string key = xanatoo::message_order_key(b->path);
  auto& orders = app.view_settings.message_orders;
  if (*order == xanatoo::MessageOrder::Source)
    orders.erase(key);
  else
    orders[key] = *order;
  xanatoo::save_view_settings(app.view_settings);

  // Every open page of the service follows; the views keep their place.
  std::vector<BufferId> pages;
  for (const DocBuffer& ob : app.buffers)
    if (!ob.placeholder && is_foreign_path(ob.path) &&
        xanatoo::message_order_key(ob.path) == key)
      pages.push_back(ob.id);
  keep_views(app);
  for (const BufferId id : pages) {
    DocBuffer& ob = buf(app, id);
    if (!xanatoo::apply_message_order(ob.doc, *order)) continue;
    drop_height_hints_for_buf(app, id);
    refresh_views_of_buf(app, id, -1, false);
  }
  app.needs_layout = true;
  flash_status(app, "Messages: " +
                        std::string(xanatoo::message_order_label(*order)) +
                        " (" + key + ")");
}

}  // namespace xanatoo::app
