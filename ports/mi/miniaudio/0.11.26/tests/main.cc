#include <miniaudio.h>
#include <extras/nodes/ma_channel_combiner_node/ma_channel_combiner_node.h>
#include <extras/nodes/ma_channel_separator_node/ma_channel_separator_node.h>
#include <extras/nodes/ma_ltrim_node/ma_ltrim_node.h>
#include <extras/nodes/ma_reverb_node/ma_reverb_node.h>
#include <extras/nodes/ma_vocoder_node/ma_vocoder_node.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

int failures = 0;

void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

void test_ring_buffer()
{
    ma_pcm_rb rb;
    check(ma_pcm_rb_init(ma_format_s16, 2, 64, NULL, NULL, &rb) == MA_SUCCESS, "ring buffer init");

    ma_uint32 frames = 48;
    void *buffer = NULL;
    check(ma_pcm_rb_acquire_write(&rb, &frames, &buffer) == MA_SUCCESS && frames == 48, "acquire 48 frames to write");
    ma_int16 *out = static_cast<ma_int16 *>(buffer);
    for (int i = 0; i < 48 * 2; ++i) {
        out[i] = static_cast<ma_int16>(i * 100 - 4000);
    }
    check(ma_pcm_rb_commit_write(&rb, frames) == MA_SUCCESS, "commit the write");
    check(ma_pcm_rb_available_read(&rb) == 48 && ma_pcm_rb_available_write(&rb) == 16,
          "48 frames to read, 16 to write");

    frames = 64;
    check(ma_pcm_rb_acquire_read(&rb, &frames, &buffer) == MA_SUCCESS && frames == 48,
          "a read is capped at what was written");
    const ma_int16 *in = static_cast<const ma_int16 *>(buffer);
    bool same = true;
    for (int i = 0; i < 48 * 2; ++i) {
        same = same && in[i] == i * 100 - 4000;
    }
    check(same, "the frames read are the frames written");
    check(ma_pcm_rb_commit_read(&rb, frames) == MA_SUCCESS && ma_pcm_rb_available_read(&rb) == 0,
          "commit the read");
    ma_pcm_rb_uninit(&rb);
}

void test_channel_converter()
{
    ma_channel_converter_config config =
        ma_channel_converter_config_init(ma_format_f32, 2, NULL, 1, NULL, ma_channel_mix_mode_default);
    ma_channel_converter converter;
    check(ma_channel_converter_init(&config, NULL, &converter) == MA_SUCCESS, "channel converter init");
    const float stereo[] = {0.25f, 0.75f, -1.0f, 0.5f, 0.0f, 0.0f};
    float mono[3] = {1.0f, 1.0f, 1.0f};
    check(ma_channel_converter_process_pcm_frames(&converter, mono, stereo, 3) == MA_SUCCESS, "stereo to mono");
    check(mono[0] == 0.5f && mono[1] == -0.25f && mono[2] == 0.0f, "stereo to mono averages the channels");
    ma_channel_converter_uninit(&converter, NULL);
}

void require_success(ma_result result)
{
    if (result != MA_SUCCESS) {
        std::fprintf(stderr, "node graph: %s\n", ma_result_description(result));
        std::exit(1);
    }
}

void test_effects()
{
    const int frames = 4096;
    static float input[3 * frames];
    static float leading[frames + 2] = {0, 0.1f, 0.5f, -0.5f};
    static float output[3 * frames];
    // An impulse, a square-wave carrier and a modulator silent for half the test.
    input[0] = 1;
    for (int i = 0; i < frames; ++i) {
        input[3 * i + 1] = (i / 32) % 2 ? 0.5f : -0.5f;
        if (i >= frames / 2) input[3 * i + 2] = (i / 48) % 2 ? 0.5f : -0.5f;
    }

    ma_node_graph graph;
    ma_node_graph_config config = ma_node_graph_config_init(3);
    require_success(ma_node_graph_init(&config, NULL, &graph));
    ma_audio_buffer_ref audio, mono;
    require_success(ma_audio_buffer_ref_init(ma_format_f32, 3, input, frames, &audio));
    require_success(ma_audio_buffer_ref_init(ma_format_f32, 1, leading, frames + 2, &mono));
    ma_data_source_node signal, padded;
    ma_data_source_node_config data = ma_data_source_node_config_init(&audio);
    require_success(ma_data_source_node_init(&graph, &data, NULL, &signal));
    data = ma_data_source_node_config_init(&mono);
    require_success(ma_data_source_node_init(&graph, &data, NULL, &padded));

    ma_channel_separator_node separator;
    ma_channel_combiner_node combiner;
    ma_ltrim_node trim;
    static ma_reverb_node reverb;
    static ma_vocoder_node vocoder;
    ma_channel_separator_node_config split = ma_channel_separator_node_config_init(3);
    ma_channel_combiner_node_config join = ma_channel_combiner_node_config_init(3);
    ma_ltrim_node_config threshold = ma_ltrim_node_config_init(1, 0.25f);
    ma_reverb_node_config room = ma_reverb_node_config_init(1, 44100);
    ma_vocoder_node_config voice = ma_vocoder_node_config_init(1, 44100);
    require_success(ma_channel_separator_node_init(&graph, &split, NULL, &separator));
    require_success(ma_channel_combiner_node_init(&graph, &join, NULL, &combiner));
    require_success(ma_ltrim_node_init(&graph, &threshold, NULL, &trim));
    require_success(ma_reverb_node_init(&graph, &room, NULL, &reverb));
    require_success(ma_vocoder_node_init(&graph, &voice, NULL, &vocoder));

    require_success(ma_node_attach_output_bus(&signal, 0, &separator, 0));
    require_success(ma_node_attach_output_bus(&separator, 0, &reverb, 0));
    require_success(ma_node_attach_output_bus(&separator, 1, &vocoder, 0));
    require_success(ma_node_attach_output_bus(&separator, 2, &vocoder, 1));
    require_success(ma_node_attach_output_bus(&padded, 0, &trim, 0));
    require_success(ma_node_attach_output_bus(&reverb, 0, &combiner, 0));
    require_success(ma_node_attach_output_bus(&vocoder, 0, &combiner, 1));
    require_success(ma_node_attach_output_bus(&trim, 0, &combiner, 2));
    require_success(ma_node_attach_output_bus(&combiner, 0, ma_node_graph_get_endpoint(&graph), 0));

    ma_uint64 read = 0;
    require_success(ma_node_graph_read_pcm_frames(&graph, output, frames, &read));
    check(read == frames, "render all three effects");
    check(output[2] == 0.5f && output[5] == -0.5f, "trim the two quiet mono frames");
    // At 44.1 kHz the wet impulse first returns after 1000 frames.
    // Sum absolute samples so opposite phases cannot cancel each other.
    double early = 0, tail = 0, quiet = 0, voiced = 0;
    for (int i = 0; i < frames; ++i) {
        (i < 1000 ? early : tail) += std::fabs(output[3 * i]);
        (i < frames / 2 ? quiet : voiced) += std::fabs(output[3 * i + 1]);
    }
    check(early < 1e-6 && tail > 1 && tail < 100, "delayed reverb tail");
    check(quiet < 1e-6 && voiced > 1 && voiced < 100, "vocoder follows the modulator");

    ma_channel_combiner_node_uninit(&combiner, NULL);
    ma_vocoder_node_uninit(&vocoder, NULL);
    ma_reverb_node_uninit(&reverb, NULL);
    ma_ltrim_node_uninit(&trim, NULL);
    ma_channel_separator_node_uninit(&separator, NULL);
    ma_data_source_node_uninit(&padded, NULL);
    ma_data_source_node_uninit(&signal, NULL);
    ma_audio_buffer_ref_uninit(&mono);
    ma_audio_buffer_ref_uninit(&audio);
    ma_node_graph_uninit(&graph, NULL);
}

} // namespace

int main()
{
    check(MA_VERSION_MAJOR == 0 && MA_VERSION_MINOR == 11 && MA_VERSION_REVISION == 26 &&
              std::strcmp(ma_version_string(), MA_VERSION_STRING) == 0,
          "version macros match ma_version_string()");
    test_ring_buffer();
    test_channel_converter();
    check(ma_reverb_node_config_init(2, 48000).sampleRate == 48000, "reverb sample rate");
    check(ma_vocoder_node_config_init(1, 44100).channels == 1, "mono vocoder");
    test_effects();
    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::puts("miniaudio 0.11.26 C++ ok");
    return 0;
}
