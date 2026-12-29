#include "ui/help_window.h"

#include "core/theme.h"

#include <gdk/gdkkeysyms.h>
#include <giomm/resource.h>
#include <glibmm/markup.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/eventcontrollerkey.h>
#include <gtkmm/scrolledwindow.h>

namespace weecrag {
namespace {

std::string load_help_text() {
  try {
    auto bytes = Gio::Resource::lookup_data_global("/com/weecrag/kwe-welcome/HELP.md");
    gsize size = 0;
    const auto* data = static_cast<const char*>(bytes->get_data(size));
    if (data != nullptr && size > 0) {
      return std::string(data, size);
    }
  } catch (const Glib::Error&) {
  }
  return "KWE Welcome help is unavailable.";
}

} // namespace

HelpWindow::HelpWindow(Gtk::Window& parent) {
  set_title("KWE Welcome Help");
  set_default_size(680, 620);
  set_transient_for(parent);
  set_modal(false);
  set_hide_on_close(true);

  m_title.set_text("HELP");
  m_title.add_css_class("wordmark");
  m_header.set_title_widget(m_title);
  m_header.set_show_title_buttons(false);
  set_titlebar(m_header);

  auto* body = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
  body->add_css_class("dialog-body");
  body->set_spacing(12);
  body->set_vexpand(true);

  m_text.set_editable(false);
  m_text.set_cursor_visible(false);
  m_text.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
  m_text.set_left_margin(4);
  m_text.set_right_margin(4);
  m_text.set_top_margin(4);
  m_text.set_bottom_margin(4);
  m_text.get_buffer()->set_text(load_help_text());
  m_text.set_hexpand(true);
  m_text.set_vexpand(true);

  auto* scroller = Gtk::make_managed<Gtk::ScrolledWindow>();
  scroller->set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  scroller->set_child(m_text);
  scroller->set_vexpand(true);
  body->append(*scroller);

  auto* footer = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
  footer->set_halign(Gtk::Align::END);
  auto* close_button = Gtk::make_managed<Gtk::Button>("Close");
  close_button->add_css_class("wc-primary");
  close_button->add_css_class("suggested-action");
  close_button->signal_clicked().connect([this] { hide(); });
  footer->append(*close_button);
  body->append(*footer);

  set_child(*body);

  auto controller = Gtk::EventControllerKey::create();
  controller->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  controller->signal_key_pressed().connect(
      [this](guint keyval, guint keycode, Gdk::ModifierType state) {
        return on_key_pressed(keyval, keycode, state);
      },
      false);
  add_controller(controller);
}

bool HelpWindow::on_key_pressed(guint keyval, guint, Gdk::ModifierType state) {
  if (keyval == GDK_KEY_Escape && (state & (Gdk::ModifierType::CONTROL_MASK |
                                            Gdk::ModifierType::ALT_MASK)) ==
                                      static_cast<Gdk::ModifierType>(0)) {
    hide();
    return true;
  }
  return false;
}

} // namespace weecrag
