/* @component audio
 * @purpose   Implementace C rozhrani hw_audio.h nad miniaudio (jediny soubor, ktery miniaudio vklada).
 * @depends   -
 * @thread    any
 *
 * Zamerne jednoduchy primocary kod: zadne tridy, zadny vlastni mezibuffer. Pevnou velikost
 * bloku zajistuje miniaudio (periodSizeInFrames; noFixedSizedCallback jen pri variable_block).
 * Callback miniaudio jen preposle ukazatel na data dal - zadna kopie, zamek ani alokace.
 *
 * Platformy: macOS (Core Audio) overeno. Windows (WASAPI) a Linux (ALSA / PulseAudio) resi
 * miniaudio stejnym kodem, ale v tomto projektu zatim NEJSOU OVERENE.
 */
#include <ithaca/audio/hw_audio.h>

#include "hw_audio_report.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Implementace miniaudio se preklada prave tady. Casti, ktere knihovna nepouziva
 * (dekodery, generatory, engine), jsou vypnute kvuli dobe prekladu a velikosti. */
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

/* ---- Hlaseni (budouci napojeni na logger) ----------------------------------------------- */

static ithaca_audio_log_fn g_log_fn = NULL;
static void* g_log_user = NULL;

void ithaca_audio_set_log_hook(ithaca_audio_log_fn fn, void* user) {
    g_log_fn = fn;
    g_log_user = user;
}

void ithaca_audio_report(int level, const char* format, ...) {
    char message[512];
    va_list args;
    if (g_log_fn == NULL || format == NULL) return;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    g_log_fn(g_log_user, level, message);
}

/* ---- Proud ------------------------------------------------------------------------------ */

struct ithaca_audio_stream {
    ma_context context;
    ma_device device;
    int is_output;                    /* 1 = vystup, 0 = vstup */
    int channels;
    int device_index;                 /* index ve vyctu; -1 = vychozi zarizeni */
    int is_default;
    ithaca_audio_render_fn render_fn; /* jen vystup */
    ithaca_audio_capture_fn capture_fn; /* jen vstup */
    void* user;
};

/* Bezi na ZVUKOVEM vlakne. Jen preposle ukazatel - zadna kopie, zamek ani alokace. */
static void on_output_data(ma_device* device, void* output, const void* input, ma_uint32 frame_count) {
    ithaca_audio_stream* stream = (ithaca_audio_stream*)device->pUserData;
    (void)input;
    stream->render_fn(stream->user, (float*)output, (uint32_t)frame_count);
}

/* Bezi na ZVUKOVEM vlakne. */
static void on_input_data(ma_device* device, void* output, const void* input, ma_uint32 frame_count) {
    ithaca_audio_stream* stream = (ithaca_audio_stream*)device->pUserData;
    (void)output;
    if (input == NULL) return;
    stream->capture_fn(stream->user, (const float*)input, (uint32_t)frame_count, stream->channels);
}

/* Bezpecna kopie retezce do pole pevne delky (vzdy ukoncena nulou). */
static void copy_text(char* destination, size_t capacity, const char* source) {
    if (capacity == 0) return;
    if (source == NULL) source = "";
    strncpy(destination, source, capacity - 1);
    destination[capacity - 1] = '\0';
}

/* ---- Vycet zarizeni --------------------------------------------------------------------- */

/* Spolecny vycet pro vystupy (want_outputs = 1) i vstupy (0). */
static int list_devices(int want_outputs, ithaca_audio_device_info* out, int capacity, int* count) {
    ma_context context;
    ma_device_info* playback_infos = NULL;
    ma_device_info* capture_infos = NULL;
    ma_uint32 playback_count = 0;
    ma_uint32 capture_count = 0;
    ma_device_info* infos = NULL;
    ma_uint32 info_count = 0;
    ma_device_type type = want_outputs ? ma_device_type_playback : ma_device_type_capture;
    ma_result result;
    ma_uint32 i;

    if (count == NULL || capacity < 0 || (out == NULL && capacity > 0)) return ITHACA_AUDIO_ERR_INVALID_ARGUMENT;
    *count = 0;

    result = ma_context_init(NULL, 0, NULL, &context);
    if (result != MA_SUCCESS) {
        ithaca_audio_report(ITHACA_AUDIO_LOG_ERROR, "audio: no backend (%s)", ma_result_description(result));
        return ITHACA_AUDIO_ERR_NO_BACKEND;
    }
    result = ma_context_get_devices(&context, &playback_infos, &playback_count, &capture_infos, &capture_count);
    if (result != MA_SUCCESS) {
        ithaca_audio_report(ITHACA_AUDIO_LOG_ERROR, "audio: cannot list devices (%s)", ma_result_description(result));
        ma_context_uninit(&context);
        return ITHACA_AUDIO_ERR_LIST_FAILED;
    }
    infos = want_outputs ? playback_infos : capture_infos;
    info_count = want_outputs ? playback_count : capture_count;

    for (i = 0; i < info_count && (int)i < capacity; ++i) {
        ithaca_audio_device_info* item = &out[i];
        ma_device_info detail;
        memset(item, 0, sizeof(*item));
        item->index = (int)i;
        item->is_default = infos[i].isDefault ? 1 : 0;
        copy_text(item->name, sizeof(item->name), infos[i].name);
        copy_text(item->backend, sizeof(item->backend), ma_get_backend_name(context.backend));
        /* Vnitrni frekvence zarizeni: dotaz navic; kdyz selze, zustane 0 (neznama). */
        if (ma_context_get_device_info(&context, type, &infos[i].id, &detail) == MA_SUCCESS &&
            detail.nativeDataFormatCount > 0) {
            item->sample_rate = (int)detail.nativeDataFormats[0].sampleRate;
        }
    }
    *count = (int)info_count;
    ma_context_uninit(&context);
    return ITHACA_AUDIO_OK;
}

int ithaca_audio_list_outputs(ithaca_audio_device_info* out, int capacity, int* count) {
    return list_devices(1, out, capacity, count);
}

int ithaca_audio_list_inputs(ithaca_audio_device_info* out, int capacity, int* count) {
    return list_devices(0, out, capacity, count);
}

/* ---- Otevreni --------------------------------------------------------------------------- */

/* Najde zarizeni podle spec NA KONTEXTU, ktery ho bude otevirat (zmena seznamu zarizeni mezi
 * vyctem a otevrenim tak neotevre jine zarizeni). Vychozi zarizeni: *use_default = 1. */
static int resolve_device(ma_context* context, int want_outputs, const ithaca_audio_spec* spec,
                          ma_device_id* device_id, int* use_default, int* index, int* is_default) {
    ma_device_info* playback_infos = NULL;
    ma_device_info* capture_infos = NULL;
    ma_uint32 playback_count = 0;
    ma_uint32 capture_count = 0;
    ma_device_info* infos = NULL;
    ma_uint32 info_count = 0;
    ma_uint32 i;
    int by_name = spec->device_name != NULL && spec->device_name[0] != '\0';

    *use_default = 0;
    *index = -1;
    *is_default = 1;
    if (!by_name && spec->device_index < 0) {
        *use_default = 1;
        return ITHACA_AUDIO_OK;
    }
    if (ma_context_get_devices(context, &playback_infos, &playback_count, &capture_infos, &capture_count) != MA_SUCCESS) {
        return ITHACA_AUDIO_ERR_LIST_FAILED;
    }
    infos = want_outputs ? playback_infos : capture_infos;
    info_count = want_outputs ? playback_count : capture_count;

    if (by_name) {
        for (i = 0; i < info_count; ++i) {
            /* Presna shoda jmena, zadny podretezec. Jmena delsi nez pole name se porovnavaji
             * v orezane podobe - stejne, jak je vraci vycet. */
            char listed_name[sizeof(((ithaca_audio_device_info*)0)->name)];
            copy_text(listed_name, sizeof(listed_name), infos[i].name);
            if (strcmp(listed_name, spec->device_name) == 0) break;
        }
        if (i == info_count) return ITHACA_AUDIO_ERR_NO_DEVICE;
    } else {
        if ((ma_uint32)spec->device_index >= info_count) return ITHACA_AUDIO_ERR_NO_DEVICE;
        i = (ma_uint32)spec->device_index;
    }
    *device_id = infos[i].id; /* kopie: pole infos plati jen do dalsiho vyctu */
    *index = (int)i;
    *is_default = infos[i].isDefault ? 1 : 0;
    return ITHACA_AUDIO_OK;
}

/* Spolecne otevreni vystupu i vstupu. */
static int open_stream(int want_outputs, const ithaca_audio_spec* spec, ithaca_audio_render_fn render_fn,
                       ithaca_audio_capture_fn capture_fn, void* user, ithaca_audio_stream** out) {
    const char* kind = want_outputs ? "output" : "input";
    ithaca_audio_stream* stream = NULL;
    ma_device_config config;
    ma_device_id device_id;
    int use_default = 0;
    int code;
    ma_result result;

    if (out == NULL) return ITHACA_AUDIO_ERR_INVALID_ARGUMENT;
    *out = NULL;
    if (spec == NULL || (want_outputs && render_fn == NULL) || (!want_outputs && capture_fn == NULL)) {
        return ITHACA_AUDIO_ERR_INVALID_ARGUMENT;
    }
    if (spec->sample_rate <= 0 || spec->channels <= 0 || spec->channels > 32 || spec->periods < 0 ||
        spec->block_size < 0 || (want_outputs && spec->block_size == 0)) {
        return ITHACA_AUDIO_ERR_INVALID_ARGUMENT;
    }

    stream = (ithaca_audio_stream*)calloc(1, sizeof(*stream));
    if (stream == NULL) return ITHACA_AUDIO_ERR_OUT_OF_MEMORY;
    stream->is_output = want_outputs;
    stream->channels = spec->channels;
    stream->render_fn = render_fn;
    stream->capture_fn = capture_fn;
    stream->user = user;

    result = ma_context_init(NULL, 0, NULL, &stream->context);
    if (result != MA_SUCCESS) {
        ithaca_audio_report(ITHACA_AUDIO_LOG_ERROR, "audio: no backend (%s)", ma_result_description(result));
        free(stream);
        return ITHACA_AUDIO_ERR_NO_BACKEND;
    }

    code = resolve_device(&stream->context, want_outputs, spec, &device_id, &use_default, &stream->device_index,
                          &stream->is_default);
    if (code != ITHACA_AUDIO_OK) {
        ithaca_audio_report(ITHACA_AUDIO_LOG_WARN, "audio: %s device not found (name '%s', index %d)", kind,
                            spec->device_name != NULL ? spec->device_name : "", spec->device_index);
        ma_context_uninit(&stream->context);
        free(stream);
        return code;
    }

    config = ma_device_config_init(want_outputs ? ma_device_type_playback : ma_device_type_capture);
    config.sampleRate = (ma_uint32)spec->sample_rate;
    config.periodSizeInFrames = (ma_uint32)spec->block_size;
    config.pUserData = stream;
    if (spec->variable_block) config.noFixedSizedCallback = MA_TRUE;
    if (spec->periods > 0) config.periods = (ma_uint32)spec->periods;
    if (want_outputs) {
        config.dataCallback = on_output_data;
        config.playback.format = ma_format_f32;
        config.playback.channels = (ma_uint32)spec->channels;
        if (spec->exclusive) config.playback.shareMode = ma_share_mode_exclusive;
        if (!use_default) config.playback.pDeviceID = &device_id;
    } else {
        config.dataCallback = on_input_data;
        config.capture.format = ma_format_f32;
        config.capture.channels = (ma_uint32)spec->channels;
        if (spec->exclusive) config.capture.shareMode = ma_share_mode_exclusive;
        if (!use_default) config.capture.pDeviceID = &device_id;
    }

    result = ma_device_init(&stream->context, &config, &stream->device);
    if (result != MA_SUCCESS) {
        ithaca_audio_report(ITHACA_AUDIO_LOG_ERROR, "audio: cannot open %s device (%s)", kind,
                            ma_result_description(result));
        ma_context_uninit(&stream->context);
        free(stream);
        return ITHACA_AUDIO_ERR_OPEN_FAILED;
    }
    *out = stream;
    return ITHACA_AUDIO_OK;
}

int ithaca_audio_open_output(const ithaca_audio_spec* spec, ithaca_audio_render_fn fn, void* user,
                             ithaca_audio_stream** out) {
    return open_stream(1, spec, fn, NULL, user, out);
}

int ithaca_audio_open_input(const ithaca_audio_spec* spec, ithaca_audio_capture_fn fn, void* user,
                            ithaca_audio_stream** out) {
    return open_stream(0, spec, NULL, fn, user, out);
}

/* ---- Beh -------------------------------------------------------------------------------- */

int ithaca_audio_start(ithaca_audio_stream* stream) {
    ma_result result;
    if (stream == NULL) return ITHACA_AUDIO_ERR_INVALID_ARGUMENT;
    if (ma_device_is_started(&stream->device)) return ITHACA_AUDIO_OK;
    result = ma_device_start(&stream->device);
    if (result != MA_SUCCESS) {
        ithaca_audio_report(ITHACA_AUDIO_LOG_ERROR, "audio: cannot start device (%s)", ma_result_description(result));
        return ITHACA_AUDIO_ERR_START_FAILED;
    }
    return ITHACA_AUDIO_OK;
}

int ithaca_audio_stop(ithaca_audio_stream* stream) {
    ma_result result;
    if (stream == NULL) return ITHACA_AUDIO_ERR_INVALID_ARGUMENT;
    if (!ma_device_is_started(&stream->device)) return ITHACA_AUDIO_OK;
    /* ma_device_stop() ceka, az zvukove vlakno zarizeni zastavi - po navratu uz callback nebezi. */
    result = ma_device_stop(&stream->device);
    if (result != MA_SUCCESS) {
        ithaca_audio_report(ITHACA_AUDIO_LOG_ERROR, "audio: cannot stop device (%s)", ma_result_description(result));
        return ITHACA_AUDIO_ERR_STOP_FAILED;
    }
    return ITHACA_AUDIO_OK;
}

void ithaca_audio_close(ithaca_audio_stream* stream) {
    if (stream == NULL) return;
    ma_device_uninit(&stream->device); /* zastavi a pocka na dobeh callbacku */
    ma_context_uninit(&stream->context);
    free(stream);
}

int ithaca_audio_info(const ithaca_audio_stream* stream, ithaca_audio_device_info* out) {
    if (stream == NULL || out == NULL) return ITHACA_AUDIO_ERR_INVALID_ARGUMENT;
    memset(out, 0, sizeof(*out));
    out->index = stream->device_index;
    out->is_default = stream->is_default;
    copy_text(out->backend, sizeof(out->backend), ma_get_backend_name(stream->context.backend));
    if (stream->is_output) {
        copy_text(out->name, sizeof(out->name), stream->device.playback.name);
        out->sample_rate = (int)stream->device.playback.internalSampleRate;
        out->period_frames = (int)stream->device.playback.internalPeriodSizeInFrames;
        out->periods = (int)stream->device.playback.internalPeriods;
        out->exclusive = stream->device.playback.shareMode == ma_share_mode_exclusive ? 1 : 0;
    } else {
        copy_text(out->name, sizeof(out->name), stream->device.capture.name);
        out->sample_rate = (int)stream->device.capture.internalSampleRate;
        out->period_frames = (int)stream->device.capture.internalPeriodSizeInFrames;
        out->periods = (int)stream->device.capture.internalPeriods;
        out->exclusive = stream->device.capture.shareMode == ma_share_mode_exclusive ? 1 : 0;
    }
    return ITHACA_AUDIO_OK;
}

const char* ithaca_audio_error_text(int code) {
    switch (code) {
        case ITHACA_AUDIO_OK: return "ok";
        case ITHACA_AUDIO_ERR_INVALID_ARGUMENT: return "invalid argument";
        case ITHACA_AUDIO_ERR_NO_BACKEND: return "no audio backend";
        case ITHACA_AUDIO_ERR_LIST_FAILED: return "cannot list audio devices";
        case ITHACA_AUDIO_ERR_NO_DEVICE: return "no such audio device";
        case ITHACA_AUDIO_ERR_OPEN_FAILED: return "cannot open the audio device";
        case ITHACA_AUDIO_ERR_START_FAILED: return "cannot start the audio device";
        case ITHACA_AUDIO_ERR_STOP_FAILED: return "cannot stop the audio device";
        case ITHACA_AUDIO_ERR_OUT_OF_MEMORY: return "out of memory";
        default: return "unknown error";
    }
}
