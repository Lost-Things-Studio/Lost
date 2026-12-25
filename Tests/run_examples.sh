#!/bin/bash
# Runs every scene of every project in Examples with a built OvGame, for a few frames: a scene passes when the game ends
# with exit code 0, no error logged (--fail-on-error). It does not judge what an example shows, only that it runs.
# Usage: Tests/run_examples.sh <OvGame binary> [example name...]
# The game needs a display: a desktop session, or xvfb-run on a headless Linux machine. On Linux, the examples' saves
# go to a temporary folder, never to the user's own. The system's language is set aside.
set -u

if [ $# -lt 1 ]; then
	echo "Usage: $0 <OvGame binary> [example name...]" >&2
	exit 2
fi

if [ ! -x "$1" ]; then
	echo "No game to run at '$1': build OvGame first" >&2
	exit 2
fi

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
GAME="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
shift

if [ $# -gt 0 ]; then
	EXAMPLES=("$@")
else
	EXAMPLES=()
	for PROJECT in "$ROOT/Examples/"*/*.loproject; do
		[ -e "$PROJECT" ] || continue
		EXAMPLES+=("$(basename "$(dirname "$PROJECT")")")
	done
fi

DATA="$(mktemp -d)"
trap 'rm -rf "$DATA"' EXIT
export XDG_DATA_HOME="$DATA"

# The examples start in their default language, whatever the machine's
export LANG=C.UTF-8
unset LC_ALL LC_MESSAGES

FAILED=0
for NAME in "${EXAMPLES[@]}"; do
	PROJECT="$ROOT/Examples/$NAME"
	if [ ! -d "$PROJECT/Assets/Scenes" ]; then
		echo "FAIL $NAME: no such example, or no scene in it"
		FAILED=1
		continue
	fi

	for SCENE in "$PROJECT/Assets/Scenes/"*.loscene; do
		SCENE="Scenes/$(basename "$SCENE")"
		LOG="$DATA/$NAME-$(basename "$SCENE" .loscene).log"

		# Thirty frames of a sixtieth of a second: what each script does as the scene starts, and its first updates
		timeout 300 "$GAME" --project "$PROJECT" --engine "$ROOT/Resources/Engine" --scene "$SCENE" \
			--frames 30 --frame-time 0.0166667 --hidden-window --fail-on-error --audio null > "$LOG" 2>&1
		CODE=$?

		if [ $CODE -eq 0 ]; then
			echo "PASS $NAME $SCENE"
		else
			REASON="exit code $CODE"
			[ $CODE -eq 2 ] && REASON="an error was logged"
			[ $CODE -eq 124 ] && REASON="stopped after 300 s (timeout)"
			echo "FAIL $NAME $SCENE: $REASON"

			# The errors, or else the end of the log
			LINES="$(sed 's/\x1b\[[0-9;]*m//g' "$LOG" | grep -E "\[ERROR\]" | head -20)"
			[ -n "$LINES" ] || LINES="$(sed 's/\x1b\[[0-9;]*m//g' "$LOG" | tail -20)"
			printf '%s\n' "$LINES" | sed 's/^/    /'
			FAILED=1
		fi
	done
done

exit $FAILED
