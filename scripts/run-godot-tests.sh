#!/usr/bin/env bash
# Charge la GDExtension dans Godot, sans interface, et lance project/tests/run_tests.gd.
#
#   GODOT=/chemin/vers/Godot_v4.7.2-stable_linux.x86_64 scripts/run-godot-tests.sh
#
# Sous Windows, utilisez l'exécutable « _console.exe » : l'autre n'écrit rien sur la sortie.
set -uo pipefail

GODOT=${GODOT:-godot}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
PROJECT="$ROOT/project"
SUCCESS_MARKER="==== BOULON : TESTS GODOT OK ===="

"$GODOT" --headless --version || { echo "Godot introuvable : définissez GODOT." >&2; exit 2; }

# Le premier import crée .godot/extension_list.cfg. Sans ce fichier, Godot ne charge pas
# l'extension quand on lance un script directement.
#
# Godot 4.7.2 plante en quittant ce tout premier import dès qu'une extension enregistre une
# classe (le CI de godot-cpp ignore la même erreur). Le fichier est écrit avant le plantage :
# on ignore donc le code de retour et on vérifie le fichier.
rm -rf "$PROJECT/.godot"
timeout 120 "$GODOT" --headless --path "$PROJECT" --import >/dev/null 2>&1 || true
if ! grep -qF "res://addons/boulon/boulon.gdextension" "$PROJECT/.godot/extension_list.cfg" 2>/dev/null; then
	echo "Échec : l'import n'a pas déclaré l'extension (fichiers compilés absents ?)." >&2
	exit 1
fi

OUTPUT=$(timeout 120 "$GODOT" --headless --path "$PROJECT" --script res://tests/run_tests.gd 2>&1)
STATUS=$?
echo "$OUTPUT"

if [[ $STATUS -ne 0 ]]; then
	echo "Échec : Godot a quitté avec le code $STATUS." >&2
	exit 1
fi
if ! grep -qF "$SUCCESS_MARKER" <<<"$OUTPUT"; then
	echo "Échec : le script de test ne s'est pas terminé." >&2
	exit 1
fi
if grep -qE "^(ERROR|SCRIPT ERROR):" <<<"$OUTPUT"; then
	echo "Échec : Godot a signalé des erreurs." >&2
	exit 1
fi
echo "Tests Godot réussis."
