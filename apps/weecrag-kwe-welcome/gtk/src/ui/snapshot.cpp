#include "ui/snapshot.h"

#include <gdk/gdk.h>
#include <glib.h>
#include <gtk/gtk.h>

#include <cctype>

namespace weecrag {
namespace {

bool save_widget_png(GtkWidget* widget, const std::string& path) {
  if (widget == nullptr) {
    return false;
  }
  const int width = gtk_widget_get_width(widget);
  const int height = gtk_widget_get_height(widget);
  if (width <= 0 || height <= 0) {
    return false;
  }
  GdkPaintable* paintable = gtk_widget_paintable_new(widget);
  if (paintable == nullptr) {
    return false;
  }
  GtkSnapshot* snapshot = gtk_snapshot_new();
  gdk_paintable_snapshot(paintable, snapshot, width, height);
  GskRenderNode* node = gtk_snapshot_free_to_node(snapshot);
  g_object_unref(paintable);
  if (node == nullptr) {
    return false;
  }
  GskRenderer* renderer = gtk_native_get_renderer(GTK_NATIVE(widget));
  if (renderer == nullptr) {
    gsk_render_node_unref(node);
    return false;
  }
  const graphene_rect_t viewport =
      GRAPHENE_RECT_INIT(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
  GdkTexture* texture = gsk_renderer_render_texture(renderer, node, &viewport);
  gsk_render_node_unref(node);
  if (texture == nullptr) {
    return false;
  }
  const bool ok = gdk_texture_save_to_png(texture, path.c_str()) == TRUE;
  g_object_unref(texture);
  return ok;
}

} // namespace

std::string snapshot_filename(const std::string& title) {
  std::string name;
  name.reserve(title.size());
  for (const unsigned char ch : title) {
    if (std::isalnum(ch) != 0) {
      name.push_back(static_cast<char>(ch));
    } else {
      name.push_back('-');
    }
  }
  if (name.empty()) {
    name = "window";
  }
  return name;
}

bool snapshot_windows(const std::string& directory) {
  if (g_mkdir_with_parents(directory.c_str(), 0700) != 0) {
    return false;
  }
  bool all_ok = true;
  GList* windows = gtk_window_list_toplevels();
  for (GList* item = windows; item != nullptr; item = item->next) {
    auto* window = GTK_WINDOW(item->data);
    GtkWidget* widget = GTK_WIDGET(window);
    if (gtk_widget_get_visible(widget) == FALSE) {
      continue;
    }
    const char* title_c = gtk_window_get_title(window);
    const std::string title = title_c != nullptr ? title_c : "";
    const std::string filename = snapshot_filename(title) + ".png";
    const std::string full_path = directory + "/" + filename;
    if (!save_widget_png(widget, full_path)) {
      g_warning("Could not snapshot window %s", full_path.c_str());
      all_ok = false;
    }
  }
  g_list_free(windows);
  return all_ok;
}

} // namespace weecrag
