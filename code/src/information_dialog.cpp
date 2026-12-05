#include "information_dialog.h"

#include <cstdio>
#include <string>
#include <sys/wait.h>

#ifndef PROJECT_VERSION
#define PROJECT_VERSION "0.1.1"
#endif

InformationDialog::InformationDialog(Gtk::Window& parent)
{
    set_title("Information");
    set_default_size(360, 160);
    set_resizable(false);
    set_transient_for(parent);
    set_modal(true);
    set_hide_on_close(true);

    m_versionLabel.set_text(
        std::string("Project version: ") + PROJECT_VERSION
    );
    m_versionLabel.set_halign(Gtk::Align::START);

    const bool installed = isPipewireAlsaInstalled();

    m_pipewireLabel.set_text(
        installed
        ? "PipeWire ALSA support (pipewire-alsa): installed"
        : "PipeWire ALSA support (pipewire-alsa): not installed"
    );
    m_pipewireLabel.set_halign(Gtk::Align::START);
    m_pipewireLabel.set_wrap(true);

    m_closeButton.set_halign(Gtk::Align::END);
    m_closeButton.signal_clicked().connect([this] {
        hide();
    });

    m_mainBox.set_margin(16);
    m_mainBox.append(m_versionLabel);
    m_mainBox.append(m_pipewireLabel);
    m_mainBox.append(m_closeButton);

    set_child(m_mainBox);
}

bool InformationDialog::isPipewireAlsaInstalled()
{
    FILE* pipe = popen(
        "dpkg-query -W -f='${db:Status-Status}' pipewire-alsa 2>/dev/null",
        "r"
    );

    if (!pipe)
        return false;

    char buffer[64]{};
    const std::size_t count = fread(buffer, 1, sizeof(buffer) - 1, pipe);
    const int status = pclose(pipe);

    return status != -1 &&
    WIFEXITED(status) &&
    WEXITSTATUS(status) == 0 &&
    std::string(buffer, count) == "installed";
}
