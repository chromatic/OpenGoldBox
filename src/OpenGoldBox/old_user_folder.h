#ifndef OPENGOLDBOX_OLD_USER_FOLDER_H
#define OPENGOLDBOX_OLD_USER_FOLDER_H

// The game's user data folder was Godot's app_userdata/OpenGold (godot/ on
// Linux) and is now OpenGold directly in the system's data folder: %APPDATA%,
// ~/Library/Application Support or ~/.local/share. Moves the old folder's
// settings, saves and other files into the new one, keeping any file the new
// folder already has, and removes the old folder once it is empty. Does
// nothing when there is no old folder. Call before anything reads the user folder.
void move_old_user_folder();

#endif
