extends HFlowContainer

const SYMBOLS := ["S", "T", "C", "I", "V", "H", "G"]


var _captions: Array[Label] = []


func _ready() -> void:
    for index in SYMBOLS.size():
        var entry := HBoxContainer.new()
        entry.mouse_filter = MOUSE_FILTER_IGNORE
        entry.theme_type_variation = &"HBoxContainerGap6"
        var swatch := ColorRect.new()
        swatch.color = get_theme_color("map_landmark_%d" % index, "OpenGoldPalette")
        swatch.custom_minimum_size = Vector2(10, 10)
        swatch.size_flags_vertical = SIZE_SHRINK_CENTER
        swatch.mouse_filter = MOUSE_FILTER_IGNORE
        entry.add_child(swatch)
        var caption := Label.new()
        caption.theme_type_variation = &"LabelText16"
        _captions.append(caption)
        entry.add_child(caption)
        add_child(entry)
    _update_labels()


func _notification(what: int) -> void:
    if what == NOTIFICATION_TRANSLATION_CHANGED and is_node_ready():
        _update_labels()


func _update_labels() -> void:
    var names := [tr("Shops"), tr("Temples"), tr("Civic"), tr("Inns"), tr("Taverns"),
        tr("Training"), tr("Travel")]
    for index in _captions.size():
        _captions[index].text = "%s  %s" % [SYMBOLS[index], names[index]]
