extends RefCounted

# Exercise the actual roster entry point and inspect the modal's item list.
static func open(scene: Node) -> Window:
    scene.get_node("PartyPanel/InventoryAction").pressed.emit()
    return scene.get_node("PartyPanel/InventoryModal")


static func items(dialog: Window) -> Tree:
    return dialog.get_node("%Items")


static func select(dialog: Window, index: int) -> void:
    var row := items(dialog).get_root().get_child(index)
    dialog.select_inventory_id(row.get_metadata(0))


static func rows(dialog: Window) -> Array:
    var result := []
    for row in items(dialog).get_root().get_children():
        var line: Dictionary = row.get_metadata(1)
        var prefix: String = line.status + " / " if line.readied else ""
        result.append(prefix + line.name)
    return result


static func read(scene: Node) -> Array:
    var dialog := open(scene)
    var result := rows(dialog)
    dialog.close()
    return result
