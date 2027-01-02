#include "voice.h"
#include <limits.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "diskio_impl.h"
#include "esp_heap_caps.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "jenny_phonemize.h"
#include "jenny_player.h"
#include "jenny_settings.h"
#include "jenny_text.h"
#include "jenny_voice.h"
#include "packs.h"
#include "say_as.h"
#include "sound.h"
#include "head_start.h"

#define DISK "/espeak"
#define DATA DISK "/espeak-ng-data"
#define FILES 4
#define TEXT_STACK (64 * 1024)  // espeak-ng keeps large buffers on the stack
#define TEXT_PRIORITY 5
#define ROOM_FOR_PHONEMES 8     // bytes for each byte of text, generously
#define SPARE 64
// How long the speaker holds back before a long answer (head_start.h).
#define HEAD_START_MOST_MS 1500
#define HEAD_SPARE_MS 150
// She begins with a moment of silence. Nobody needs to wait for that: it is left out, but for the last bit.
#define SILENT 0.01f            // of full scale; her voice is around 0.1 to 0.27
#define KEEP_SILENT_MS 40

extern uint8_t voice_tables[], voice_tables_end[];  // tables.S
extern const char say_as_txt[] asm("_binary_say_as_txt_start");

static bool ready, silent;
static SemaphoreHandle_t wanted, done;
static struct { const char *text; char *phonemes; int result; } job;

// ---- espeak-ng's data, from memory: it reads its files once, at the start ----------------------------------------

static const uint8_t *image;
static size_t image_size;

static size_t sector(void) { return image[11] | image[12] << 8; }  // the FAT's own first sector says how long they are
static DSTATUS disk_status_(BYTE drive) { (void)drive; return STA_PROTECT; }
static DRESULT disk_read_(BYTE drive, BYTE *to, DWORD first, UINT count)
{
    (void)drive;
    const size_t at = (size_t)first * sector(), bytes = (size_t)count * sector();
    if (at > image_size || bytes > image_size - at) return RES_PARERR;
    memcpy(to, image + at, bytes);
    return RES_OK;
}
static DRESULT disk_write_(BYTE drive, const BYTE *from, DWORD first, UINT count) { (void)drive, (void)from, (void)first, (void)count; return RES_WRPRT; }
static DRESULT disk_ioctl_(BYTE drive, BYTE what, void *answer)
{
    (void)drive;
    if (what == CTRL_SYNC) return RES_OK;
    if (what == GET_SECTOR_COUNT) return *(DWORD *)answer = image_size / sector(), RES_OK;
    if (what == GET_SECTOR_SIZE) return *(WORD *)answer = sector(), RES_OK;
    return RES_ERROR;
}

static int start_espeak(void)
{
    static const ff_diskio_impl_t disk = {disk_status_, disk_status_, disk_read_, disk_write_, disk_ioctl_};
    BYTE drive = 0xFF;
    if (ff_diskio_get_drive(&drive) != ESP_OK) return -10;
    ff_diskio_register(drive, &disk);
    const char name[] = {(char)('0' + drive), ':', 0};
    FATFS *files = NULL;
    int result = -11;
    const esp_vfs_fat_conf_t how = {.base_path = DISK, .fat_drive = name, .max_files = FILES};
    if (esp_vfs_fat_register_cfg(&how, &files) == ESP_OK) {
        if (f_mount(files, name, 1) == FR_OK) result = jenny_espeak_init(DATA);
        f_mount(NULL, name, 0);
        esp_vfs_fat_unregister_path(DISK);
    }
    ff_diskio_unregister(drive);
    return result;
}

// ---- text to phonemes, in a task of its own: it needs a big stack, which lies in PSRAM ------------------------------

static int phonemes_of(const char *text, char *out)
{
    const size_t size = strlen(text) * ROOM_FOR_PHONEMES + SPARE;
    char *clean = heap_caps_malloc(size, MALLOC_CAP_SPIRAM), *plain = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    int result = -1;
    out[0] = 0;
    if (clean && plain && jenny_pre_phonemize(text, clean, size) >= 0 && jenny_espeak(clean, plain, size) >= 0) {
        if (!plain[0]) result = 0;  // nothing in it can be said, such as ")"
        else if (jenny_heteronyms(text, plain, JENNY_PUNCTUATION, clean, size) >= 0 && jenny_respell(clean, JENNY_PUNCTUATION, out, size) >= 0)
            result = (int)strlen(out);
    }
    heap_caps_free(clean);
    heap_caps_free(plain);
    return result;
}

static void text_task(void *unused)
{
    (void)unused;
    for (;;) {
        xSemaphoreTake(wanted, portMAX_DELAY);
        if (job.text) {
            job.result = phonemes_of(job.text, job.phonemes);
        } else {
            heap_caps_malloc_extmem_enable(0);  // what espeak-ng keeps goes to PSRAM: the fast memory is the ear's
            job.result = start_espeak();
            heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
        }
        xSemaphoreGive(done);
    }
}

static int ask_text_task(const char *text, char *phonemes)
{
    job.text = text;
    job.phonemes = phonemes;
    xSemaphoreGive(wanted);
    xSemaphoreTake(done, portMAX_DELAY);
    return job.result;
}

// The sounds of a text, words from the pronunciation list as they are said there. NULL: nothing to say, or no memory.
static char *phonemes_for(const char *text)
{
    const size_t size = say_as(say_as_txt, text, NULL, 0) + 1;
    char *said = heap_caps_malloc(size, MALLOC_CAP_SPIRAM), *phonemes = heap_caps_malloc(size * ROOM_FOR_PHONEMES + SPARE, MALLOC_CAP_SPIRAM);
    bool good = said && phonemes;
    if (good) {
        say_as(say_as_txt, text, said, size);
        good = ask_text_task(said, phonemes) > 0;
    }
    heap_caps_free(said);
    if (good) return phonemes;
    heap_caps_free(phonemes);
    return NULL;
}

// ---- the voice ---------------------------------------------------------------------------------------------------

static const char *load(void)
{
    const char *wrong = packs_load("espeak", NULL, 0, &image_size);
    if (wrong) return wrong;
    uint8_t *files = heap_caps_malloc(image_size, MALLOC_CAP_SPIRAM);
    if (!files) return "no memory for the voice";
    image = files;
    wrong = packs_load("espeak", files, image_size, &image_size);
    if (!wrong && ask_text_task(NULL, NULL) != 0) wrong = "espeak-ng did not start";
    image = NULL;
    heap_caps_free(files);
    if (wrong) return wrong;
    const size_t room = voice_tables_end - voice_tables;
    size_t got = 0;
    wrong = packs_load("voice", voice_tables, room, &got);
    return wrong ? wrong : got == room ? NULL : "the voice's pack does not fit this program";
}

const char *voice_init(void)
{
    wanted = xSemaphoreCreateBinary();
    done = xSemaphoreCreateBinary();
    if (!wanted || !done
        || xTaskCreatePinnedToCoreWithCaps(text_task, "text", TEXT_STACK, NULL, TEXT_PRIORITY, NULL, 0, MALLOC_CAP_SPIRAM) != pdPASS)
        return "no memory for the voice";
    const char *wrong = load();
    if (wrong) return wrong;
    if (jenny_voice_init() != ESP_OK || jenny_player_init() != ESP_OK) return "her work room is too small";
    ready = true;
    return NULL;
}

bool voice_ready(void) { return ready; }

typedef struct {
    const jenny_stats_t *made;
    int pieces, letters[JENNY_MAX_PIECES];
    int silence;                      // samples so far, until she begins
    bool begun;
} Speech;

// How long she takes before a piece's first sound and for each chunk, and the silence taken off where two pieces meet.
// This is what the P4 needed on the bench; from her first answer on it is what was measured. How long the work takes
// hardly changes, so the last answer tells it. The silence differs from one sentence to the next: there it is a running
// average, as phones do it, so that one odd sentence does not upset the next.
#define JOIN_MEMORY 8           // answers
static int piece_ms = 600, chunk_ms = 600, join_ms = 300;

static atomic_int to_spare_us;  // what others may take of her time until she hands over her next sound

static head_start_t pace(const Speech *s, int left_out)
{
    return (head_start_t){.piece_ms = piece_ms, .chunk_ms = chunk_ms, .spare_ms = HEAD_SPARE_MS,
        .chunk_sound_ms = JENNY_CHUNK * JENNY_HOP * 1000 / JENNY_SAMPLE_RATE, .gap_ms = -join_ms,
        .left_out_ms = left_out * 1000 / JENNY_SAMPLE_RATE, .made = s->made->made};
}

static int piece_sound_ms(const Speech *s, int piece) { return (int)(s->made->frames[piece] * 1000LL * JENNY_HOP / JENNY_SAMPLE_RATE); }

// How far ahead she is of what she needs from here on. Nothing before the speaker has begun: until then all of her time is hers.
static void count_spare(const Speech *s)
{
    const int lead = jenny_player_lead_ms(), at = s->made->at_piece;
    const head_start_t how = pace(s, 0);
    const int spare = lead < 0 ? 0 : lead - how.spare_ms - still_needed_ms(&how, piece_sound_ms(s, 0), s->letters, s->pieces, at, piece_sound_ms(s, at), s->made->at_chunk);
    atomic_store(&to_spare_us, spare > 0 ? spare * 1000 : 0);
}

static int hold_back_ms(const Speech *s, int left_out)       // left_out: samples of silence taken off the beginning
{
    if (s->pieces < 2 && !s->made->made) return 0;
    const head_start_t how = pace(s, left_out);
    const int most = head_start_ms(&how, piece_sound_ms(s, 0), s->letters, s->pieces);
    return most > HEAD_START_MOST_MS ? HEAD_START_MOST_MS : most;
}

static void to_speaker(const float *samples, int count, void *user)
{
    Speech *s = user;
    if (!s->begun) {
        int first = 0;
        s->silence += count;
        while (first < count && fabsf(samples[first]) < SILENT) ++first;
        if (first == count) return;
        first -= KEEP_SILENT_MS * JENNY_SAMPLE_RATE / 1000;
        if (first > 0) samples += first, count -= first;
        jenny_player_head_start(hold_back_ms(s, s->silence - count) * 1000LL);
        s->begun = true;
    }
    jenny_player_push(samples, count);
    count_spare(s);
}

static void measure(const jenny_stats_t *made)
{
    if (jenny_voice_stopped()) return;
    if (made->own_piece_runs) piece_ms = (int)(made->own_piece_us / made->own_piece_runs / 1000);
    if (made->own_chunk_runs) chunk_ms = (int)(made->own_chunk_us / made->own_chunk_runs / 1000);
    if (made->pieces > 1) join_ms += ((int)(made->left_out * 1000LL / JENNY_SAMPLE_RATE / (made->pieces - 1)) - join_ms) / JOIN_MEMORY;
}

bool voice_say(const char *text, double speed, Spoken *how)
{
    *how = (Spoken){0};
    if (!ready || !text || !text[0]) return false;
    const int64_t t0 = esp_timer_get_time();
    jenny_voice_go();
    char *phonemes = phonemes_for(text);
    bool said = phonemes;
    how->text_ms = (int)((esp_timer_get_time() - t0) / 1000);
    if (said) {
        jenny_player_stats_t played = {0};
        jenny_stats_t made = {0};
        Speech speech = {.made = &made};
        speech.pieces = jenny_voice_pieces(phonemes, speech.letters);
        sound_amplifier(!silent);
        const int64_t t1 = esp_timer_get_time();
        said = jenny_player_start(0) == ESP_OK;
        if (said) {
            said = jenny_voice_say(phonemes, speed, to_speaker, &speech, &made) == ESP_OK;
            measure(&made);
            how->voice_ms = (int)((esp_timer_get_time() - t1) / 1000);
            jenny_player_finish(&played);
            how->stopped = jenny_voice_stopped();
            int count = 0;
            const int16_t *sound = jenny_player_pcm(&count);
            fingerprint_add(&how->kept, sound, count);
            how->made = played.made;
            if (!how->stopped) vTaskDelay(pdMS_TO_TICKS(SOUND_OUT_MS));  // the last of it is still on its way
        }
        sound_amplifier(false);
        how->began_at = played.samples ? t1 + played.first_sound_us : 0;
        how->sound_ms = (int)(made.samples * 1000LL / JENNY_SAMPLE_RATE);
        how->waits = played.underruns;
    }
    heap_caps_free(phonemes);
    return said;
}

_Static_assert(VOICE_PLACES == JENNY_PLACES, "voice.h and jenny_voice.h differ");

bool voice_prepare(int place, const char *text, double speed, bool (*stop)(void))
{
    static uint32_t there[VOICE_PLACES];  // what lies in each place: its text and speed
    if (!ready || !text || !text[0] || place < 0 || place >= VOICE_PLACES) return false;
    const uint32_t what = esp_rom_crc32_le(esp_rom_crc32_le(1, (const uint8_t *)&speed, sizeof speed), (const uint8_t *)text, strlen(text)) | 1;
    if (there[place] == what) return true;
    there[place] = 0;
    char *phonemes = phonemes_for(text);
    if (phonemes && jenny_voice_prepare(place, phonemes, speed, stop)) there[place] = what;
    heap_caps_free(phonemes);
    return there[place] == what;
}

void voice_wake_speaker(bool on) { sound_amplifier(on && ready && !silent); }
void voice_silent(bool on) { silent = on; }

bool voice_begun(void) { return jenny_player_lead_ms() >= 0; }
bool voice_has_time(int us) { return jenny_player_lead_ms() == INT_MAX || atomic_load(&to_spare_us) >= us; }

void voice_disturbed(int us)
{
    jenny_voice_disturbed();
    atomic_fetch_sub(&to_spare_us, us);
}

void voice_stop(void)
{
    sound_amplifier(false);
    jenny_voice_stop();
    jenny_player_stop();
}
