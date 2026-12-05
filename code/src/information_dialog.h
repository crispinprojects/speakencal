#pragma once

#include <gtkmm.h>

class InformationDialog : public Gtk::Window
{
public:
    explicit InformationDialog(Gtk::Window& parent);

private:
    bool isPipewireAlsaInstalled();

    Gtk::Box m_mainBox{Gtk::Orientation::VERTICAL, 12};
    Gtk::Label m_versionLabel;
    Gtk::Label m_pipewireLabel;
    Gtk::Button m_closeButton{"Close"};
};
