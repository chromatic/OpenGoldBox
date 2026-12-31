extends RefCounted


# Explicit line breaks let Godot measure the tooltip height before placing it.
static func wrap(description: String, font: Font, size: int, width: float) -> String:
    var lines := PackedStringArray()
    for paragraph in description.split("\n"):
        var line := ""
        for word in paragraph.split(" ", false):
            var next := word if line.is_empty() else line + " " + word
            if not line.is_empty() and font.get_string_size(next, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x > width:
                lines.append(line)
                next = word
            line = next
        lines.append(line)
    return "\n".join(lines)
