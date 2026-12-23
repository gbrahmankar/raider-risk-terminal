#!/bin/sh
# gab : installs the git hooks that run sync_base.sh after pull / checkout / pull --rebase.
# run once per clone : sh scripts/setup_hooks.sh
# hooks log every run to .git/sync_base.log (kept to the last ~1000 lines).

root=$(cd "$(dirname "$0")/.." && pwd)
git_dir=$(git -C "$root" rev-parse --git-dir) || exit 1
case "$git_dir" in /*|?:*) ;; *) git_dir="$root/$git_dir" ;; esac
hooks="$git_dir/hooks"
mkdir -p "$hooks"

hook_body()
{
	cat <<'EOF'
#!/bin/sh
# gab : installed by setup_hooks.sh. runs sync_base.sh and logs to .git/sync_base.log.
name=$(basename "$0")
root=$(git rev-parse --show-toplevel)
log="$(git rev-parse --absolute-git-dir)/sync_base.log"
stamp() { date '+%Y-%m-%d %H:%M:%S'; }

case "$name" in
	post-checkout) [ "$3" = "1" ] || { echo "[$(stamp)] $name : file checkout, skipped" >> "$log"; exit 0; } ;;
	post-rewrite)  [ "$1" = "rebase" ] || { echo "[$(stamp)] $name ($1) : not a rebase, skipped" >> "$log"; exit 0; } ;;
esac

{
	echo "[$(stamp)] $name $* : head $(git rev-parse --short HEAD)"
	sh "$root/scripts/sync_base.sh" 2>&1
	echo "[$(stamp)] $name : sync_base exit $?"
} | tee -a "$log"

if [ "$(wc -l < "$log")" -gt 2000 ]; then
	tail -n 1000 "$log" > "$log.tmp" && mv "$log.tmp" "$log"
fi
exit 0
EOF
}

write_hook()
{
	name=$1
	file="$hooks/$name"
	if [ -f "$file" ] && ! grep -q 'sync_base.sh' "$file"; then
		echo "setup_hooks: $file already exists and isn't ours, leaving it alone" >&2
		return
	fi
	hook_body > "$file"
	chmod +x "$file"
	echo "setup_hooks: installed $name"
}

write_hook post-merge
write_hook post-checkout
write_hook post-rewrite

hooks_path=$(git -C "$root" config --get core.hooksPath)
if [ -n "$hooks_path" ]; then
	echo "setup_hooks: note : core.hooksPath is '$hooks_path'; these hooks only run if the hooks there forward to .git/hooks." >&2
fi

sh "$root/scripts/sync_base.sh"
