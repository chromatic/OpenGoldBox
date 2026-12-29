extends RefCounted

# Exercise the actual roster entry point and inspect the modal's item list.
static func open(scene: Node) -> Window:
    scene.get_node("PartyPanel/InventoryAction").pressed.emit()
    return scene.get_node("PartyPanel/InventoryModal")


static func items(dialog: Window) -> ItemList:
    return dialog.get_node("Panel/%Items")


static func select(dialog: Window, index: int) -> void:
    dialog.select_inventory_id(items(dialog).get_item_metadata(index).id)


static func rows(dialog: Window) -> Array:
    var result := []
    var list := items(dialog)
    for row in list.item_count:
        var line: Dictionary = list.get_item_metadata(row)
        var prefix: String = line.status + " / " if line.readied else ""
        result.append(prefix + line.name)
    return result


static func read(scene: Node) -> Array:
    var dialog := open(scene)
    var result := rows(dialog)
    dialog.close()
    return result
