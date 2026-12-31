extends Control

# A party member's portrait outside its card, a picture or a picture button:
# hovering it tells the member's hit points and conditions, as the card does.
const MemberTooltip := preload("res://scenes/member_tooltip.gd")

var vitals := ""
var portrait_hint := ""


func _get_tooltip(_at_position: Vector2) -> String:
    return _tooltip()


func _tooltip() -> String:
    var status := vitals if not vitals.is_empty() else tooltip_text
    if not portrait_hint.is_empty():
        return portrait_hint if status.is_empty() else status + "\n" + portrait_hint
    return status


func _make_custom_tooltip(_for_text: String) -> Object:
    return null if vitals.is_empty() else MemberTooltip.telling(_tooltip)
