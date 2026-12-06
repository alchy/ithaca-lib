// @component third_party-tests
// @purpose   Smoke test miniaudio: inicializace kontextu a vycet zarizeni (bez prehravani).
// @depends   -
#include <doctest.h>

#include <string>

// Implementace miniaudio se preklada prave v tomto souboru. Casti, ktere test nepotrebuje
// (dekodery, engine, ...), jsou vypnute kvuli dobe prekladu.
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

TEST_CASE("miniaudio: kontext a vycet zarizeni") {
    ma_context context;
    const ma_result init_result = ma_context_init(nullptr, 0, nullptr, &context);
    REQUIRE_MESSAGE(init_result == MA_SUCCESS, "ma_context_init: ", std::string(ma_result_description(init_result)));

    ma_device_info* playback_infos = nullptr;
    ma_uint32 playback_count = 0;
    ma_device_info* capture_infos = nullptr;
    ma_uint32 capture_count = 0;
    const ma_result list_result =
        ma_context_get_devices(&context, &playback_infos, &playback_count, &capture_infos, &capture_count);
    CHECK_MESSAGE(list_result == MA_SUCCESS, "ma_context_get_devices: ", std::string(ma_result_description(list_result)));

    MESSAGE("zvukovy backend: ", std::string(ma_get_backend_name(context.backend)),
            ", vystupu: ", playback_count, ", vstupu: ", capture_count);
    if (list_result == MA_SUCCESS) {
        if (playback_count == 0) {
            // Stroj bez zvukove karty (napr. CI): neni to chyba knihovny, test projde.
            MESSAGE("POZNAMKA: zadne vystupni zvukove zarizeni, vycet je prazdny.");
        }
        for (ma_uint32 i = 0; i < playback_count; ++i) {
            CHECK(playback_infos[i].name[0] != '\0');
            MESSAGE("  vystup ", i, ": ", std::string(playback_infos[i].name));
        }
    }

    CHECK(ma_context_uninit(&context) == MA_SUCCESS);
}
