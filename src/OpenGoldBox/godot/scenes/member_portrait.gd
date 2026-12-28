extends Control

# A party member's portrait outside its card, a picture or a picture button:
# hovering it tells the member's hit points and conditions, as the card does.
const MemberTooltip := preload("res://scenes/member_tooltip.gd")

var vitals := ""


func _get_tooltip(_at_position: Vector2) -> String:
    return vitals if not vitals.is_empty() else tooltip_text


func _make_custom_tooltip(_for_text: String) -> Object:
    return null if vitals.is_empty() else MemberTooltip.telling(func() -> String: return vitals)
