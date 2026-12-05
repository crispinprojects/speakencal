# SpeakenCal (Gtk4 Speaking Calendar)

SpeakenCal is a desktop calendar built with C++ and [Gtkmm 4.18](https://www.gtkmm.org/) on Debian 13 Trixie which uses a built-in speech synthesizer to read out event titles and times. This is my Gtk version of my Qt [Talk Calendar](https://github.com/crispinprojects/talkcalendar) project for anyone using a modern Gtk desktop supporting Gtk 4. It does not have as many features as the Talk Calendar project but is fully functional as a speaking calendar. I am not expecting this Gtk Calendar to be popular and it is a backup project should the Qt Group discontinue the development of the [Qt Free Edition](https://kde.org/community/whatiskde/kdefreeqtfoundation/).

A screenshot of SpeakenCal is shown below. 

![](speakencal.png)


## Core Features

* built with C++ & Gtkmm 4.18
* month-view calendar
* export and import iCalendar files (backup and restore)
* event colour selector
* built-in speech synthesizer
* events and settings stored in SQlite database file

## Pre-built binary

A pre-built binary of the latest version of SpeakenCal for x86 Linux computers can be downloaded from the binary directory.  Once downloaded and unzipped make sure that SpeakenCal has executable permissions before running. To change permissions and run SpeakenCal from the terminal use the commands below.
```
chmod +x speakencal
./speakcencal
```
## Audio (Pipewire)

Audio output is routed through PipeWire. Debian 13 uses PipeWire by default on desktop environments. If PipeWire is running, it takes exclusive control of the hardware, blocking direct aplay commands unless routed through it. Ensure the PipeWire ALSA plugin is installed using the command below.

```
sudo apt install pipewire-alsa
```

The Help->Information menu item displays the current project version and if Pipewire is installed. 

![](speakencal-info.png)


## Audio Trouble Shooting

Try playing a test audio wav file through the PipeWire/Pulse virtual device as shown below.

```
aplay -D pipewire test.wav
```
If this works then audio is setup correctly on your system.

PipeWire is a modern Linux sound server that sits between applications and the hardware drivers (ALSA). It acts as a smart traffic controller that:

• Mixes audio from multiple apps simultaneously (e.g., a browser video + terminal commands).

• Automatically switches outputs when you plug or unplug USB speakers or Bluetooth headphones.

• Lets you control individual app volumes.

## Desktop File

To install SpeakenCal locally copy the  "speakencal.desktop" file into in the ***~/.local/share/applications/***  directory. If the applications directory does not exist create it. You will need to modify the desktop file so that it uses your user name and the directory where you install local programs. 

A desktop file has a .desktop extension and provides metadata about an application such as its name, icon, command to execute and other properties. The "speakencal.desktop" file is shown below. You need to modify this by using your own user name and directory locations. In this example it is assumed that local applications are installed in a folder called Software (/home/your_user_name/Software). Some people use a folder called "Programs". The Exec variable defines the command to execute when launching an application, in this case, the "speakendcal" binary executable. The Icon variable specifies the path to the icon file associated with the application. The Path variable specifies that  SpeakenCal should use this directory as its working directory and so it is where the calendar database is stored. In a .desktop file, you need to use absolute and full paths.

```
[Desktop Entry]
Version=0.1.1
Type=Application
Name= SpeakenCal 
Comment=Speaking Calendar 
Icon=/home/your_user_name/Software/speakencal/speakencal.png
Exec=/home/your_user_name/Software/speakencal/speakencal
Path=/home/your_user_name/Software/speakencal
X-GNOME-UsesNotifications=true
Categories=Office;
MimeType=text/calendar;
StartupNotify=true
Name[en_GB]=SpeakenCal
```

Copy your modified  "speakencal.desktop" file to ***~/.local/share/applications/***. To do this you can use your graphical file manager or the terminal command below.

```
cp speakencal.desktop /home/your_user_name/.local/share/applications
```

Again change "your_user_name" to your user name. Note that ***.local*** is a hidden directory and you need to tick the "Show Hidden Files" option in the file explorer to display it.

You can now run SpeakenCal from the system menu. It should be located in the "Office Category". 

You can also copy your modified  "speakencal.desktop" to ~/.config/autostart so that SpeakenCal starts up when the computer is switched on.

## Calendar Interface

SpeakenCal uses a month view calendar with a bottom list view to display day events when a day is selected. To create a new event select a day on the calendar and then the Event->New Event menu button. To edit an event, select it in day list view and then select the Event->Edit Event menu button. Likewise to delete an event select it in the day list view panel and use the Event->Delete Event.

![](speakencal-menu.png)

Preferences can be configured using the preferences dialog. This is called using the Calendar->Preferences menu button.

![](speakencal-preferences.png)

You can change the event day colour used to marks days with events from within the  preferences dialog. 

![](speakencal-event-colour.png)

## Speaking

**Speak Events:** Select a day with events and use Event->Speak Events menu button or press the spacebar.

**Speak Time:** Use the Calendar->Speak Time or press the T key.


### Build on Debian 13 

To build Gtkmm Calendar from source on Debian 13 you need install C++, make and the Gtkmm development library called libgtkmm-4.0-dev.

Install the development tools and gtkmm using the commands below.

```
sudo apt update
sudo apt install g++ make pkg-config libgtkmm-4.0-dev
sudo apt install libsqlite3-dev
```
The source code can be found in the code directory.

Use the MakeFile to compile the project.

```
make
```

## License

Distributed under the **[GPL-2.0-or-later](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html)**.

The gtkmm 4.18 toolkit is licensed under the **GNU LGPL 2.1 or later**


## Author

* **Alan Crispin** [Github](https://github.com/crispinprojects)


## Project Status

Active.

## Acknowledgements

* [Gtkmm](https://www.gtkmm.org/)

* [Programming with gtkmm 4](https://gnome.pages.gitlab.gnome.org/gtkmm-documentation/index.html)

* [Gtkmm Gitlab](https://gitlab.gnome.org/GNOME/gtkmm)






