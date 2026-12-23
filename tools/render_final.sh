#!/bin/bash
# Renders the four 4K ProRes files one after another. Run it again to carry on after an interruption.
SELF=$(realpath "$0"); cd "/mnt/c/Users/$(cmd.exe /c 'echo %USERNAME%' 2>/dev/null | tr -d '\r')/space-battle" || exit 1
D=${OUT:-final_4k}; mkdir -p $D; cp "$(dirname "$SELF")/gpu_load.ps1" build/; cp -n build/space_battle.exe build/space_battle_$D.exe  # its own copy, so a rebuild cannot change the film halfway
R="./build/space_battle_$D.exe --no-window --no-open --size ${SIZE:-3840x2160} --spp ${SPP:-128} --prores"
say() { echo "$(date '+%F %T') $*" | tee -a $D/progress.txt; }
good() { [ -f "$1" ] && [ "$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$1" | tr -d '\r,')" = 1324 ] && [ -z "$(ffmpeg -nostdin -v error -i "$1" -f null - 2>&1 | head -1)" ]; }
# ALLOW=Resolve lets it run beside an open program that holds graphics memory without rendering.
# Shares the card: two renderers at once made the driver time out, so this one steps aside while another program uses the GPU.
X=space_battle_$D.exe; P=; trap '[ -n "$P" ] && rm -f "$P"; taskkill.exe /IM $X /F > /dev/null 2>&1; exit 1' TERM INT
others() { local r=$(powershell.exe -NoProfile -ExecutionPolicy Bypass -File build/gpu_load.ps1 -allow "${ALLOW:-none}" 2>/dev/null | tr -d '\r'); case "$r" in *CHECKED*) echo "$r" | sed -n 's/^BUSY //p' | paste -sd, ;; *) echo "unknown, the check failed";; esac; }
quiet() { local calm=0 told= o; while [ $calm -lt 3 ]; do o=$(others); if [ -n "$o" ]; then calm=0; [ -n "$told" ] || say "WAITING for the GPU: $o"; told=1; else calm=$((calm + 1)); fi; sleep 5; done; }
polite() {  # name, options: render, frozen between frames whenever somebody else needs the card
  local n=$1 calm=0 o; shift; P=$D/$n/pause; mkdir -p $D/$n; rm -f $P; quiet
  $R "$@" --out $D/$n >> $D/$n.log 2>&1 & local pid=$!
  while kill -0 $pid 2>/dev/null; do
    sleep 2; o=$(others)
    if [ -n "$o" ]; then calm=0; [ -f $P ] || { touch $P; say "PAUSED $n at $(ls $D/$n/frames 2>/dev/null | wc -l) frames, stepping aside for: $o"; }
    elif [ -f $P ]; then calm=$((calm + 1)); [ $calm -lt 2 ] || { rm -f $P; say "RESUMED $n"; }; fi
  done; rm -f $P; wait $pid
}
take() {  # name, room needed in GB, options
  local n=$1 room=$2; shift 2; [ -f $D/$n.ok ] && return 0
  for try in 1 2 3; do
    local free=$(df --output=avail -BG /mnt/c | tail -1 | tr -dc 0-9) have=$(du -sB1G $D/$n 2>/dev/null | cut -f1); have=${have:-0}; if [ $((free + have)) -lt $room ]; then say "STOPPED before $n: only $free GB free"; exit 1; fi
    say "START $n (try $try, $free GB free)"; polite $n "$@"; local e=$?
    if [ $e = 0 ] && good $D/$n/$n.mov; then mv $D/$n/$n.mov $D/$n.mov; touch $D/$n.ok; say "DONE $n: $(du -h $D/$n.mov | cut -f1)"; return 0; fi
    say "FAILED $n (exit $e): $(tail -1 $D/$n.log)"
    if tail -3 $D/$n.log | grep -q "device lost"; then say "STOPPED: the graphics driver was reset; not trying again by itself"; exit 1; fi; sleep 60
  done; say "STOPPED at $n after three tries"; exit 1
}
take space_battle_master 80 --master
take space_battle_edit 45 --reuse $D/space_battle_master
take space_battle_shoulder 80 --take shoulder
[ -f $D/space_battle_shoulder.ok ] && rm -rf $D/space_battle_shoulder/frames  # its frames are safe in the checked ProRes file; the next take needs the room
take space_battle_pilot 80 --take pilot
say "ALL DONE"
