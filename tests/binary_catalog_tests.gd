extends SceneTree

# The game loads locale/*.mo, which tools/localization.py --binary makes from the
# .po files because Godot parses a .po one byte at a time. The game's own loader
# (i18n::load_catalogs) reads each .mo at once, because Godot's takes about
# 64,000 system calls at every start. Every message must
# read the same from either file: its translation, its plural forms, and the
# one kept apart by its context.

var failures := 0

func fail(text: String) -> void:
	failures += 1
	print("BUG: ", text)

func compare(language: String) -> void:
	var from_po: Translation = load("res://locale/%s.po" % language)
	var from_mo: Translation = load("res://locale/%s.mo" % language)
	if from_po == null or from_mo == null:
		fail("%s: a catalog did not load (.po %s, .mo %s)" % [language, from_po, from_mo])
		return
	var keys: Array = from_po.get_message_list()
	if keys.size() < 1000:
		fail("%s: the .po holds only %d messages" % [language, keys.size()])
	if keys.size() != from_mo.get_message_list().size():
		fail("%s: %d messages in the .po, %d in the .mo" % [language, keys.size(), from_mo.get_message_list().size()])
	var differing := 0
	for key in keys:
		var source := String(key)
		if from_po.get_message(source) != from_mo.get_message(source):
			differing += 1
			if differing <= 5:
				fail("%s: %s reads differently from the .mo" % [language, source.c_escape()])
	if differing > 0:
		fail("%s: %d messages read differently" % [language, differing])

func compare_plurals(language: String) -> void:
	var from_po: Translation = load("res://locale/%s.po" % language)
	var from_mo: Translation = load("res://locale/%s.mo" % language)
	var plural := "{count} items"
	for count in range(6):
		var in_po := from_po.get_plural_message("{count} item", plural, count)
		var in_mo := from_mo.get_plural_message("{count} item", plural, count)
		if in_po != in_mo or in_po.is_empty():
			fail("%s: the plural for %d is '%s' in the .po and '%s' in the .mo" % [language, count, in_po, in_mo])
	if from_po.get_message("Withdraw", "vault") != from_mo.get_message("Withdraw", "vault") or from_mo.get_message("Withdraw", "vault").is_empty():
		fail("%s: the vault's Withdraw differs" % language)
	if language == "es" and from_mo.get_message("Withdraw", "vault") != "Retirar":
		fail("es: the vault's Withdraw is not Retirar")

# The lifecycle autoload loads the catalogs when it is ready, after _initialize.
func _initialize() -> void:
	call_deferred("run")

# What the translation server answers, which the game's own loader filled, must
# read as the .po does.
func compare_server(language: String) -> void:
	var from_po: Translation = load("res://locale/%s.po" % language)
	TranslationServer.set_locale(language)
	var differing := 0
	for key in from_po.get_message_list():
		var parts := String(key).split(char(4))
		var source := parts[-1]
		var context := StringName(parts[0] if parts.size() > 1 else "")
		if TranslationServer.translate(source, context) != from_po.get_message(source, context):
			differing += 1
			if differing <= 5:
				fail("%s: the server answers %s differently" % [language, source.c_escape()])
	var plural := "{count} items"
	for count in range(6):
		if TranslationServer.translate_plural("{count} item", plural, count) != from_po.get_plural_message("{count} item", plural, count):
			fail("%s: the server's plural for %d differs" % [language, count])
	if TranslationServer.translate("Withdraw", "vault") != from_po.get_message("Withdraw", "vault"):
		fail("%s: the server's vault Withdraw differs" % language)
	if language == "es" and TranslationServer.translate("Withdraw", "vault") != "Retirar":
		fail("es: the server's vault Withdraw is not Retirar")

func run() -> void:
	for language in ["en", "es", "fr"]:
		compare(language)
		compare_plurals(language)
		compare_server(language)
	var loaded := TranslationServer.get_loaded_locales()
	if not loaded.has("en") or not loaded.has("es") or not loaded.has("fr"):
		fail("the project loads %s, not English, Spanish and French" % [loaded])
	if failures == 0:
		print("Binary catalogs match their .po files")
	quit(0 if failures == 0 else 1)
