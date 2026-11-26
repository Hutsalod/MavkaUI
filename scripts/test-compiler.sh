#!/bin/bash
# Компілює приклади у C, збирає разом із рушієм і запускає тести (gcc/clang, ASan+UBSan).
set -eo pipefail
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
mkdir -p build
FLAGS="-Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -g -Iengine"
python3 tools/mavkac.py examples/лічильник.м -o build/app.c
$CC $FLAGS engine/tests/test_compiled_app.c build/app.c engine/mavkaui.c -o build/test_compiled_app
build/test_compiled_app
python3 tools/mavkac.py examples/стрічка.м -o build/list.c
$CC $FLAGS engine/tests/test_list_app.c build/list.c engine/mavkaui.c -o build/test_list_app
build/test_list_app
python3 tools/mavkac.py examples/нотатки.м -o build/notes.c
$CC $FLAGS engine/tests/test_notes_app.c build/notes.c engine/mavkaui.c -o build/test_notes_app
build/test_notes_app
python3 tools/mavkac.py examples/профіль.м -o build/profile.c
$CC $FLAGS engine/tests/test_profile_app.c build/profile.c engine/mavkaui.c -o build/test_profile_app
build/test_profile_app
python3 tools/mavkac.py examples/налаштування.м -o build/settings.c
$CC $FLAGS engine/tests/test_settings_app.c build/settings.c engine/mavkaui.c -o build/test_settings_app
build/test_settings_app
python3 tools/mavkac.py examples/галерея.м -o build/gallery.c
$CC $FLAGS engine/tests/test_gallery_app.c build/gallery.c engine/mavkaui.c -o build/test_gallery_app
build/test_gallery_app
python3 tools/mavkac.py examples/мова.м -o build/lang.c
$CC $FLAGS engine/tests/test_lang_app.c build/lang.c engine/mavkaui.c -o build/test_lang_app
build/test_lang_app
