#!/bin/sh
# Builds and runs TriBot's tests on a computer, no board needed. CXX may name any C++20 compiler;
# RUN may name a program that runs the result, such as a WebAssembly runtime.
set -e
cd "$(dirname "$0")/../.."
out="${OUT_DIR:-build/host-tests}"
mkdir -p "$out"
board=main/boards/tribot-ai
flags="-std=c++20 -O1 -I main -I main/music -I $board"
${CXX:-g++} $flags -o "$out/logic" scripts/tests/tribot_logic_test.cc \
    main/music/music_match.cc main/music/music_intent.cc main/music/music_menu.cc main/music/music_taste.cc main/music/hls_stream.cc \
    $board/reminders.cc $board/bond.cc $board/care_safety.cc $board/care_knowledge.cc $board/guided_exercise.cc \
    $board/mood_journal.cc $board/user_memory.cc $board/mascot_director.cc $board/mascot_engine.cc \
    $board/mascot_motion.cc $board/mascot_pack.cc $board/sound_meter.cc $board/echo_reference.cc
$RUN "$out/logic"
python=$(command -v python3 || command -v python)
for name in test_pack_mascot test_pack_songs test_tribot_config test_web_flasher; do
    "$python" -m unittest discover -s scripts/tests -p "$name.py"
done
