# Jenny toy

A talking toy for children aged 6 to 10. It listens, thinks and speaks on an ESP32-P4, with no internet.

| Part | What it does | Where |
| --- | --- | --- |
| Ear | speech to words (Conformer-CTC, 13.2M weights, taught in 4 bits), trained on children's speech | `main/ear_*`, `main/front`, `knowledge/ear_weights.bin` |
| Brain | words to an answer: stories, jokes, sums, facts, comfort | `main/brain.c`, `knowledge/jenny.brain` |
| Voice | Jenny, with espeak-ng for the sounds of words | `main/voice`, `knowledge/voice.bin`, `components/espeak-ng` |
| Hearing | wake word, when speech starts and stops, the talk button | `main/hearing.cc`, `main/turn.c` |
| Hearing over her own voice | takes her voice out of the sound, so the wake word can interrupt her | `main/overhear.c`, `main/echo.c`, `components/speexdsp` |

Board: Waveshare ESP32-P4-NANO (chip v3.x, 32 MB PSRAM, 16 MB flash). ESP-IDF v5.5.7.

## Build, flash, talk

In an ESP-IDF terminal:

    idf.py -p COM9 build flash
    python tools/toy_log.py COM9

`toy_log.py` only shows and logs what happens: the toy needs no PC, just power. Wait for
READY, then say "Hey Jarvis" or press BOOT, and ask something. `--hours 3` runs the long test.

## The 4-bit ear

Every weight of the ear's 16 layers is one of 15 steps, learned in training. `tools/make_packs.py` squeezes them into the
flash; at the start they are unpacked to 8 bits in PSRAM, once, and the same 8-bit code runs as for an 8-bit ear. So speed
and working memory are the same, and the flash has room for the whole toy, her voice included. The front and the last
layer keep 8 bits. The toy with the 8-bit ear is the repository `jenny-toy`.

The build stops when the packs do not fit the flash (`partitions.csv`).

## Put another ear on the toy

    pip install -r tools/requirements.txt
    python tools/make_ear.py model.onnx --clips folder_of_wavs
    python tests/test_ear.py

What the ear reads from sound is written down once, in `tools/ear_sound.py`. The build stops when the ear's weights
were made for other rules.

## Change something she says

    python tools/change_words.py 'old words' 'new words'

It changes the wording in the brain pack and shows each sentence before and after. What the brain listens for stays the
same. Then run the brain test and flash.

## Teach her something new from a phone

Once, before the first build: `python tools/make_key.py`. The secret half of the key stays outside the project; keep a copy of it.

Once for each toy: `python tools/make_sticker.py COM9`. It gives the toy the name and password of its own Wi-Fi and shows its
sticker, a square code which the Jenny app scans. Run it again to see the same sticker again.

    python tools/make_update.py --add joke 'Why ...? Because ...!'

Put `updates/jenny_1.update` in the app (`assets/updates/jenny.update`). Hold the talk button for 3 seconds: the toy starts its
update mode (`update/`) and makes its own Wi-Fi, without internet. The app joins it and sends the file. Without the app: join
the Wi-Fi, open the page it shows, choose the file and send it. After a minute without a phone she is the toy again. She keeps what
she had unless the update is signed with our key, is newer, and her brain opens with it. The words arrive in one of two
places in the flash by turns, so a loss of power never leaves her without words. An update holds words only: new skills
need a new program.

The board's Wi-Fi chip (ESP32-C5) is delivered empty. It needs ESP-Hosted 3.1.0, the version in `update/main/idf_component.yml`.

## A word she says wrongly

Put it in `knowledge/say_as.txt` as `written = said`, such as `dino = dyno`. Jokes and stories keep their own spelling.
`tests/test_say_as.py` stops at a hyphenated word nobody has listened to yet.

## Checks

GitHub Actions runs `tests/test_ear.py`, `tests/test_packs.py`, `tests/test_brain.c`, `tests/test_update.py`, `tests/test_label.py` and the build on every push and every pull
request. Speed, memory, microphone and speaker need the board.

## Licences

See `NOTICE.txt`. espeak-ng is GPL v3 (`COPYING-espeak-ng`).
