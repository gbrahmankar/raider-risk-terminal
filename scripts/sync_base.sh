#!/bin/sh
# gab : syncs baseline_utils into base/ (include -> base/include, source -> base/source, minus main.cpp).
# base/VERSION holds the baseline_utils commit that base/ matches. nothing is copied when it already matches;
# otherwise only changed / new files are copied and files gone from baseline_utils are removed.
# only committed baseline_utils state is synced, so the hash always describes what's in base/.
# runs from .git/hooks on pull / checkout, or by hand : sh scripts/sync_base.sh
# override the source location with BASELINE_UTILS=<path>.

root=$(cd "$(dirname "$0")/.." && pwd)
src=${BASELINE_UTILS:-"$root/../baseline_utils"}
dst="$root/base"
version_file="$dst/VERSION"

if [ ! -d "$src/include" ] || [ ! -d "$src/source" ]; then
	echo "sync_base: baseline_utils not found at '$src', skipping" >&2
	exit 0
fi

new_commit=$(git -C "$src" rev-parse HEAD 2>/dev/null)
if [ -z "$new_commit" ]; then
	echo "sync_base: '$src' isn't a git repo, skipping" >&2
	exit 0
fi

old_commit=""
[ -f "$version_file" ] && old_commit=$(sed -n 's/^baseline_utils \([0-9a-f]*\).*/\1/p' "$version_file" | head -n 1)

if [ "$old_commit" = "$new_commit" ]; then
	echo "sync_base: base/ already at baseline_utils $new_commit"
	exit 0
fi

dirty=$(git -C "$src" status --porcelain --untracked-files=no -- include source | grep -v ' source/main.cpp$')
if [ -n "$dirty" ]; then
	echo "sync_base: baseline_utils has uncommitted changes in include/ or source/, commit them first. skipping" >&2
	echo "$dirty" >&2
	exit 0
fi

list=$(mktemp)
git -C "$src" ls-files -- include source | grep -v '^source/main.cpp$' > "$list"

copied=0
while IFS= read -r path; do
	if [ ! -f "$dst/$path" ] || ! cmp -s "$src/$path" "$dst/$path"; then
		mkdir -p "$(dirname "$dst/$path")"
		cp "$src/$path" "$dst/$path" || { rm -f "$list"; exit 1; }
		echo "  copied  $path"
		copied=$((copied + 1))
	fi
done < "$list"

removed=0
if [ -d "$dst/include" ] || [ -d "$dst/source" ]; then
	for path in $(cd "$dst" && find include source -type f 2>/dev/null); do
		if ! grep -qxF "$path" "$list"; then
			rm -f "$dst/$path"
			echo "  removed $path"
			removed=$((removed + 1))
		fi
	done
	(cd "$dst" && find include source -depth -type d -empty -delete 2>/dev/null)
fi
rm -f "$list"

printf 'baseline_utils %s\r\n' "$new_commit" > "$version_file"
echo "sync_base: base/ ${old_commit:-<none>} -> $new_commit ($copied copied, $removed removed)"
