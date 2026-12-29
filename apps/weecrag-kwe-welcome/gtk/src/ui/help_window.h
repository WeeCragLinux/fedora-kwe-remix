#pragma once

#include <gtkmm/headerbar.h>
#include <gtkmm/label.h>
#include <gtkmm/textview.h>
#include <gtkmm/window.h>

namespace weecrag {

class HelpWindow final : public Gtk::Window {
public:
  explicit HelpWindow(Gtk::Window& parent);
  ~HelpWindow() override = default;

private:
  bool on_key_pressed(guint keyval, guint keycode, Gdk::ModifierType state);

  Gtk::HeaderBar m_header;
  Gtk::Label m_title;
  Gtk::TextView m_text;
};

} // namespace weecrag
