#include "core/settings.h"
#include "ui/snapshot.h"
#include "ui/themewatcher.h"
#include "ui/window.h"

#include <adwaita.h>
#include <gdk/gdk.h>
#include <giomm/application.h>
#include <glib.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <gtk/gtk.h>
#include <gtkmm/application.h>
#include <gtkmm/window.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

struct ApplicationState {
  Glib::RefPtr<Gtk::Application> application;
  std::unique_ptr<weecrag::Window> window;
  weecrag::WindowOptions next_options;
  std::string snapshot_dir;

  void ensure_window() {
    if (!window) {
      window = std::make_unique<weecrag::Window>(application, next_options);
      next_options = {};
    }
  }

  void present() {
    ensure_window();
    window->present();
  }
};

int on_command_line(GApplication*, GApplicationCommandLine* command_line,
                    gpointer user_data) {
  auto* state = static_cast<ApplicationState*>(user_data);
  int argc = 0;
  gchar** argv = g_application_command_line_get_arguments(command_line, &argc);
  bool autostart = false;
  for (int index = 1; index < argc; ++index) {
    const std::string arg = argv[index];
    if (arg == "--autostart") {
      autostart = true;
    } else if (arg == "--version") {
      g_application_command_line_print(command_line, "%s\n",
                                       WEECRAG_KWE_WELCOME_VERSION);
      g_strfreev(argv);
      return 0;
    } else if (arg == "--help" || arg == "-h") {
      g_application_command_line_print(command_line, "Usage: weecrag-kwe-welcome [--autostart]\n");
      g_strfreev(argv);
      return 0;
    } else {
      g_application_command_line_printerr(command_line, "Unknown option: %s\n", arg.c_str());
      g_strfreev(argv);
      return 2;
    }
  }
  g_strfreev(argv);

  if (autostart) {
    weecrag::Settings settings;
    if (settings.welcome_completed()) {
      return 0;
    }
    state->next_options.first_run = true;
  }
  state->present();
  return 0;
}

} // namespace

int main(int argc, char* argv[]) {
  const char* snapshot_env = g_getenv("WEECRAG_KWE_WELCOME_GTK_SNAPSHOT");
  const bool snapshot_mode = snapshot_env != nullptr && snapshot_env[0] != '\0';

  ApplicationState state;
  if (snapshot_mode) {
    state.snapshot_dir = snapshot_env;
  }
  Gio::Application::Flags flags = Gio::Application::Flags::HANDLES_COMMAND_LINE;
  if (snapshot_mode) {
    flags |= Gio::Application::Flags::NON_UNIQUE;
  }
  state.application = Gtk::Application::create("com.weecrag.kwe-welcome", flags);

  state.application->signal_startup().connect([&state] {
    Glib::set_application_name("KWE Welcome");
    Gtk::Window::set_default_icon_name("weecrag-kwe-welcome");
    weecrag::installApplicationStylesheet();
    if (GdkDisplay* display = gdk_display_get_default()) {
      gtk_icon_theme_add_resource_path(gtk_icon_theme_get_for_display(display),
                                       "/com/weecrag/kwe-welcome/icons");
    }
    auto quit = Gio::SimpleAction::create("quit");
    quit->signal_activate().connect([&state](const Glib::VariantBase&) {
      if (state.window && !state.window->prepare_quit()) {
        return;
      }
      if (state.window) {
        state.window->set_visible(false);
      }
      state.application->quit();
    });
    state.application->add_action(quit);
    state.application->set_accel_for_action("app.quit", "<Control>q");
  });

  state.application->signal_activate().connect([&state] { state.present(); });
  g_signal_connect(state.application->gobj(), "command-line", G_CALLBACK(on_command_line),
                   &state);

  if (snapshot_mode) {
    // Give the window, probe thread and theme watcher time to settle.
    Glib::signal_timeout().connect_once(
        [&state] {
          if (state.window) {
            weecrag::snapshot_windows(state.snapshot_dir);
          }
          if (state.window) {
            state.window->set_visible(false);
          }
          state.application->quit();
        },
        3000);
  }

  const int status = state.application->run(argc, argv);
  state.window.reset();
  return status;
}
