/*
 * Copyright 2026 Alan Crispin <crispinalan@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/**
 * @file preferences_dialog.cpp
 * @brief Implementation of the Preferences dialog.
 * @details This file implements the modal dialog used to view and change
 *          application preferences.
 *
 * The preferences include:
 * - Event day colour
 * - 24-hour speech mode
 * - Speech tempo
 * - Speak at startup
 * - Display description
 * - Display end time
 * - Calendar tooltips
 *
 * @author Alan Crispin
 * @date 2026
 */
#include "preferences_dialog.h"

#include <iostream>

/**
 * @brief Returns the default application preferences.
 * @details Constructs and returns an `AppPreferences` object containing the
 *          default settings for SpeakenCal.
 *
 * Defaults include:
 * - Default event day colour
 * - 12-hour speech mode
 * - Speech speed `17`
 * - No speech at startup
 * - Description display disabled
 * - End time display disabled
 * - Tooltips enabled
 *
 * @return A populated `AppPreferences` object containing default values.
 */
AppPreferences AppPreferences::defaults()
{
    AppPreferences p;

    Gdk::RGBA defaultColour;
    defaultColour.set_rgba(1.0, 0.8, 0.4, 1.0);

    p.event_colour = defaultColour.to_string();

    p.use_24_hour_speech = false;
    p.speech_speed = 17;
    p.talk_at_startup = false;

    p.display_description = false;
    p.display_end_time = false;

    p.tooltips_enabled = true;

    return p;
}

/**
 * @brief Constructs the Preferences dialog.
 * @details Creates a modal preferences window and populates it with the
 *          supplied initial preference values.
 *
 * The constructor:
 * - Sets the dialog title and modal behaviour.
 * - Creates the colour chooser.
 * - Builds the preference controls.
 * - Loads the initial values into the UI.
 *
 * @param parent Parent window for the dialog.
 * @param initial Initial preference values to display.
 * @param onApplied Callback invoked when the user applies the preferences.
 *
 * @see setup_controls()
 * @see set_values()
 * @see on_apply()
 */
PreferencesDialog::PreferencesDialog(
    Gtk::Window& parent,
    const AppPreferences& initial,
    Callback onApplied)
: values(initial),
colour(),
onApplied(std::move(onApplied)),
contentBox(Gtk::Orientation::VERTICAL),
colourBox(Gtk::Orientation::HORIZONTAL),
speedBox(Gtk::Orientation::HORIZONTAL),
buttonBox(Gtk::Orientation::HORIZONTAL),
colourButton("Choose Event Colour..."),
colourLabel(),
use24Check("Use 24-hour speech"),
displayDescCheck("Display description"),
displayEndCheck("Display end time"),
tooltipCheck("Show calendar tooltips"),
speedSpin(),
startupCheck("Speak the time at start-up"),
//resetAllCheck_("Reset all preferences"),
resetAllButton("Reset Defaults"),
applyButton("Apply"),
cancelButton("Cancel")
{
    set_title("Preferences");

    set_transient_for(parent);
    set_modal(true);
    set_default_size(520, 420);
    colorDialog = Gtk::ColorDialog::create();
    resetGuard_ = false;
    setup_controls();
    set_values(initial);
}

/**
 * @brief Builds the preference controls and dialog layout.
 * @details Creates the following UI elements:
 * - Event colour chooser button
 * - Colour label
 * - 24-hour speech checkbox
 * - Speech tempo spinner
 * - Speak-at-startup checkbox
 * - Display description checkbox
 * - Display end time checkbox
 * - Tooltip checkbox
 * - Reset defaults button
 * - Apply button
 * - Cancel button
 *
 * @see on_apply()
 * @see on_cancel()
 * @see on_choose_colour()
 */
void PreferencesDialog::setup_controls()
{
    contentBox.set_margin(12);
    contentBox.set_spacing(10);

    set_child(contentBox);

    // Event colour
    colourBox.set_spacing(8);

    colourButton.signal_clicked().connect(
        [this] {
            on_choose_colour();
        });

    colourBox.append(colourButton);
    colourBox.append(colourLabel);
    contentBox.append(colourBox);

    // Speech options
    contentBox.append(use24Check);

    auto* speedLabel = Gtk::make_managed<Gtk::Label>("Speech Tempo:");

    speedBox.set_spacing(8);

    speedSpin.set_range(8.0, 20.0);

    // gtkmm 4 uses set_increments(), not set_step_increment().
    speedSpin.set_increments(1.0, 1.0);
    speedSpin.set_value(17.0);

    // Optional: display as a whole number.
    // If this line gives an error on your gtkmm version, remove it.
    speedSpin.set_digits(0);

    speedBox.append(*speedLabel);
    speedBox.append(speedSpin);

    contentBox.append(speedBox);

    contentBox.append(startupCheck);

    // Display options
    contentBox.append(displayDescCheck);
    contentBox.append(displayEndCheck);

    // Tooltip option
    contentBox.append(tooltipCheck);

    resetAllButton.signal_clicked().connect(
        [this] {
            on_reset_all_toggled();
        });

    contentBox.append(resetAllButton);

    // Buttons
    buttonBox.set_spacing(8);
    buttonBox.set_halign(Gtk::Align::END);

    applyButton.signal_clicked().connect(
        [this] {
            on_apply();
        });

    cancelButton.signal_clicked().connect(
        [this] {
            on_cancel();
        });

    buttonBox.append(applyButton);
    buttonBox.append(cancelButton);

    contentBox.append(buttonBox);

    // gtkmm 4 note:
    // Do not call show_all() here.
    // CalendarWindow will call present() on the dialog.
}

/**
 * @brief Populates the dialog controls with preference values.
 * @details Updates all UI controls to reflect the supplied preference values.
 *
 * @param theValues Preference values to display in the dialog.
 *
 * @see update_colour_display()
 */
void PreferencesDialog::set_values(const AppPreferences& theValues)
{
    values = theValues;

    Gdk::RGBA parsed;

    if (parsed.set(values.event_colour))
        colour = parsed;
    else
        colour.set_rgba(1.0, 0.8, 0.4, 1.0);

    use24Check.set_active(values.use_24_hour_speech);

    displayDescCheck.set_active(values.display_description);
    displayEndCheck.set_active(values.display_end_time);

    tooltipCheck.set_active(values.tooltips_enabled);

    speedSpin.set_value(static_cast<double>(values.speech_speed));

    startupCheck.set_active(values.talk_at_startup);

    update_colour_display();
}

/**
 * @brief Updates the colour display label.
 * @details Sets the colour label text to the current colour value.
 *
 * @see colour
 * @see colourLabel
 */
void PreferencesDialog::update_colour_display()
{
    colourLabel.set_text(colour.to_string());
}

/**
 * @brief Applies the current UI values and invokes the apply callback.
 * @details Collects the current state of all preference controls into the
 *          internal `values` object, then calls the supplied callback.
 *
 * After applying:
 * - The updated preferences are passed to `onApplied`.
 * - The dialog is hidden.
 *
 * @see onApplied
 * @see on_cancel()
 */
void PreferencesDialog::on_apply()
{
    values.event_colour = colour.to_string();

    values.use_24_hour_speech = use24Check.get_active();

    values.display_description = displayDescCheck.get_active();
    values.display_end_time = displayEndCheck.get_active();

    values.tooltips_enabled = tooltipCheck.get_active();

    values.speech_speed = static_cast<int>(speedSpin.get_value());
    values.talk_at_startup = startupCheck.get_active();

    if (onApplied)
        onApplied(values);

    hide();
}

/**
 * @brief Closes the Preferences dialog without applying changes.
 * @details Hides the dialog.
 */
void PreferencesDialog::on_cancel()
{
    hide();
}

/**
 * @brief Resets all preference controls to their default values.
 * @details Loads the default preference set into the dialog UI.
 *
 * @see AppPreferences::defaults()
 * @see set_values()
 */
void PreferencesDialog::on_reset_all_toggled()
{
    // Put all controls back to the default values.
    set_values(AppPreferences::defaults());
}

/**
 * @brief Opens the colour chooser for the event day colour.
 * @details Presents a GTK colour dialog and updates the internal colour value
 *          if the user makes a selection.
 *
 * If the user cancels, the previous colour is retained.
 *
 * @see update_colour_display()
 */
void PreferencesDialog::on_choose_colour()
{
    if (!colorDialog)
        colorDialog = Gtk::ColorDialog::create();

    auto callback =
    [this](const Glib::RefPtr<Gio::AsyncResult>& result)
    {
        try
        {
            Gdk::RGBA newColour = colorDialog->choose_rgba_finish(result);
            colour = newColour;
            update_colour_display();
        }
        catch (const Gtk::DialogError&)
        {
            // User cancelled the colour chooser.
        }
        catch (const Glib::Error& error)
        {
            std::cerr << "Could not choose colour: "
            << error.what() << '\n';
        }
    };

    colorDialog->choose_rgba(*this, colour, callback);
}
