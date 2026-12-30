extends RefCounted

# Both inventory controls use this order. A smaller view can omit fields while
# retaining the same headings, cells and item identity.
const FIELDS := [&"name", &"value", &"status", &"weight"]
const RATIOS := [6, 2, 3, 2]


static func columns(included: Array) -> Array:
    return FIELDS.filter(func(field: StringName) -> bool: return field in included)


static func heading(view: Object, field: StringName) -> String:
    match field:
        &"name": return view.tr("Item")
        &"value": return view.tr("Value")
        &"status": return view.tr("Equipped")
        &"weight": return view.tr("Weight")
    return ""


static func ratio(field: StringName) -> int:
    return RATIOS[FIELDS.find(field)]


static func text_row(entry: Dictionary, fields: Array) -> PackedStringArray:
    var cells := PackedStringArray()
    for field: StringName in fields:
        cells.append(entry.get(field, "—"))
    return cells


static func tooltip(entry: Dictionary) -> String:
    var lines := PackedStringArray()
    for field in ["quantity_hint", "combat_stats", "reason"]:
        var line: String = entry.get(field, "")
        if not line.is_empty():
            lines.append(line)
    return "\n".join(lines)
