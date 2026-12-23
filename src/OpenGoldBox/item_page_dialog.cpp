#include "item_page_dialog.h"
#include "godot_images.h"
#include "godot_nodes.h"
#include "localization.h"
#include <godot_cpp/classes/accept_dialog.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/texture_rect.hpp>

using namespace godot;

namespace presentation
{
void show_item_page(Node &view, const opengold::por::ItemPage &page, const String &item)
{
    auto &dialog = required_node<AcceptDialog>(view, "%ItemPage");
    auto &map = required_node<TextureRect>(dialog, "Rows/Map");
    map.set_visible(page.map.has_value());
    map.set_texture(page.map ? Ref<Texture2D>(image_texture(*page.map)) : Ref<Texture2D>());
    auto &text = required_node<Label>(dialog, "Rows/Text");
    text.set_visible(!page.map);
    text.set_text(String::utf8(page.text.c_str()));
    dialog.set_title(page.map ? item : i18n::format(N_("The {item} reads:"), {{"item", item}}));
    dialog.reset_size();
    dialog.popup_centered();
}
} // namespace presentation
