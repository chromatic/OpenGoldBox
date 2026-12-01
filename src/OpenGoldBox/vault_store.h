#ifndef OPENGOLDBOX_VAULT_STORE_H
#define OPENGOLDBOX_VAULT_STORE_H

#include "application_settings.h"
#include "godot_path.h"
#include "opengold/vault_service.h"

// Where the game being played keeps its vault (the Options screen's Vaults),
// the folder vaults outside the saved games are written in, and the game's
// own folder, whose files turn another game's item into its own.
inline opengold::por::VaultStore vault_store(const settings::Settings &settings)
{
    return {settings::vault_place(), settings::vault_folder(),
            presentation::path_from_godot(settings.game_folder(settings.chosen_game()))};
}

#endif
