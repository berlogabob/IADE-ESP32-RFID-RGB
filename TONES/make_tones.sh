#!/bin/sh
# Placeholder tones for the four lamp states. Copy the output to the SD card as
# /01/001.mp3 .. /01/004.mp3 — folder addressing, because DFPlayer's bare
# "play track N" indexes files by copy order, not by name.
#
#   001  startup / nothing placed   off     C5  523.25
#   002  sphere A in holder A       pink    E5  659.26
#   003  sphere B in holder B       blue    G5  783.99
#   004  mismatch, either way       purple  E5 + G5 together
#
# Swap the frequencies here rather than re-deriving the commands. Real music
# replaces the files later; the sketch only knows track numbers.
#
# Three deliberate choices, all because the output is a small speaker on the
# module's own amp:
#   - An octave above middle C. At 261Hz a small driver flaps instead of
#     sounding a pitch; from ~500Hz up it actually reproduces the fundamental.
#   - Triangle, not sine. A pure sine gives the driver nothing but the
#     fundamental; the harmonics of a triangle are what a small cone renders
#     best, so the note reads as a note. Not square — that is harsh and buzzy.
#   - High-pass at 250Hz. Removes excursion the speaker cannot turn into sound,
#     which is heard as vibration rather than tone.
#
# sox rather than ffmpeg: ffmpeg's `sine` source comes out at ~0.125 amplitude,
# inaudibly quiet through this amp.

set -e
cd "$(dirname "$0")"

DUR=0.7
VOL=0.8          # headroom below clipping; the module's amp is not gentle
# ponytail: fast attack, long decay — a plucked shape reads as a struck note.
# A flat envelope with hard edges pops.
FADE="fade t 0.005 $DUR 0.5"
CLEAN="highpass 250"

tone() {  # tone <file> <freq>
  sox -n -r 44100 -c 1 "$1" synth $DUR triangle "$2" vol $VOL $CLEAN $FADE
}

tone 001.mp3 523.25   # C5 — startup
tone 002.mp3 659.26   # E5 — pink
tone 003.mp3 783.99   # G5 — blue

# Purple is pink+blue, so its tone is those two notes together, not a third
# pitch. Halve each before mixing so the sum cannot clip, then normalise back up
# to the level of the pure tones — two detuned notes beat against each other and
# land ~6dB down otherwise, which reads as "the purple one is broken".
sox -n -r 44100 -c 1 /tmp/_e5.wav synth $DUR triangle 659.26 vol 0.4 $CLEAN $FADE
sox -n -r 44100 -c 1 /tmp/_g5.wav synth $DUR triangle 783.99 vol 0.4 $CLEAN $FADE
sox -m /tmp/_e5.wav /tmp/_g5.wav 004.mp3 norm -2.4
rm -f /tmp/_e5.wav /tmp/_g5.wav

for f in 001 002 003 004; do
  printf '%s  ' "$f.mp3"
  sox $f.mp3 -n stat 2>&1 | grep -E "Rough|Maximum amplitude" | tr -s ' \n' ' '
  echo
done
