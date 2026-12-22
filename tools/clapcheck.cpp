#include "TempHome.h"

#include <clap/clap.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <vector>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (! ok) ++failures;
}

template <typename T> const T* extension (const clap_plugin* p, const char* id) { return static_cast<const T*> (p->get_extension (p, id)); }
}

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    const TempHome home;
    void* library = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
    check (library != nullptr, "library loads");
    if (library == nullptr) return 1;
    const auto* entry = static_cast<const clap_plugin_entry*> (dlsym (library, "clap_entry"));
    check (entry != nullptr && entry->init (argv[1]), "entry");
    const auto* factory = static_cast<const clap_plugin_factory*> (entry->get_factory (CLAP_PLUGIN_FACTORY_ID));
    const auto* about = factory->get_plugin_descriptor (factory, 0);
    std::printf ("      %s, %s, %s\n", about->id, about->name, about->version);
    clap_host host { CLAP_VERSION, nullptr, "clapcheck", "", "", "1", [] (const clap_host*, const char*) -> const void* { return nullptr; }, [] (const clap_host*) {}, [] (const clap_host*) {}, [] (const clap_host*) {} };
    const auto* p = factory->create_plugin (factory, &host, about->id);
    check (p != nullptr && p->init (p), "plugin starts");
    if (p == nullptr) return 1;

    const auto* params = extension<clap_plugin_params> (p, CLAP_EXT_PARAMS);
    check (params != nullptr && params->count (p) >= 21, "parameters");
    const auto* ports = extension<clap_plugin_audio_ports> (p, CLAP_EXT_AUDIO_PORTS);
    clap_audio_port_info in {}, out {};
    check (ports != nullptr && ports->get (p, 0, true, &in) && ports->get (p, 0, false, &out) && in.channel_count == 2 && out.channel_count == 2, "stereo ports");
    const auto inputs = ports->count (p, true);

    check (p->activate (p, 48000, 1, 256) && p->start_processing (p), "activate");
    std::vector<std::vector<float>> data (2 * inputs + 2, std::vector<float> (256));
    std::vector<float*> lines;
    for (auto& d : data) lines.push_back (d.data());
    std::vector<clap_audio_buffer> from (inputs);
    for (std::size_t i = 0; i < inputs; ++i) from[i] = { &lines[2 * i], nullptr, 2, 0, 0 };
    clap_audio_buffer to { &lines[2 * inputs], nullptr, 2, 0, 0 };
    const clap_input_events none { nullptr, [] (const clap_input_events*) -> uint32_t { return 0; }, [] (const clap_input_events*, uint32_t) -> const clap_event_header* { return nullptr; } };
    const clap_output_events sink { nullptr, [] (const clap_output_events*, const clap_event_header*) { return true; } };
    double late = 0;
    bool finite = true;
    for (int n = 0; n < 200; ++n)
    {
        for (auto& d : data) std::fill (d.begin(), d.end(), 0.0f);
        if (n == 0) data[0][0] = data[1][0] = 1;
        clap_process job {};
        job.steady_time = n * 256;
        job.frames_count = 256;
        job.audio_inputs = from.data();
        job.audio_outputs = &to;
        job.audio_inputs_count = inputs;
        job.audio_outputs_count = 1;
        job.in_events = &none;
        job.out_events = &sink;
        p->process (p, &job);
        for (int i = 0; i < 256; ++i)
        {
            const float v = data[2 * inputs][std::size_t (i)];
            finite = finite && std::isfinite (v);
            if (n > 80) late += double (v) * v;
        }
    }
    check (finite && late > 1e-9, "reverb tail comes out");
    p->stop_processing (p);
    p->deactivate (p);

    const auto* state = extension<clap_plugin_state> (p, CLAP_EXT_STATE);
    struct Store
    {
        std::vector<char> bytes;
        std::size_t at = 0;
    } store;
    const clap_ostream write { &store, [] (const clap_ostream* s, const void* from, uint64_t size) -> int64_t {
                                  auto& b = static_cast<Store*> (s->ctx)->bytes;
                                  b.insert (b.end(), static_cast<const char*> (from), static_cast<const char*> (from) + size);
                                  return int64_t (size);
                              } };
    const clap_istream read { &store, [] (const clap_istream* s, void* into, uint64_t size) -> int64_t {
                                 auto& b = *static_cast<Store*> (s->ctx);
                                 const auto n = std::min<std::size_t> (size, b.bytes.size() - b.at);
                                 std::memcpy (into, b.bytes.data() + b.at, n);
                                 b.at += n;
                                 return int64_t (n);
                             } };
    check (state != nullptr && state->save (p, &write) && ! store.bytes.empty() && state->load (p, &read), "state saves and loads");

    const auto* gui = extension<clap_plugin_gui> (p, CLAP_EXT_GUI);
    uint32_t w = 0, h = 0;
    check (gui != nullptr && gui->create (p, CLAP_WINDOW_API_X11, false) && gui->get_size (p, &w, &h), "window opens");
    std::printf ("      %u x %u\n", w, h);
    if (gui != nullptr) gui->destroy (p);
    p->destroy (p);
    entry->deinit();
    std::printf ("%d failures\n", failures);
    return failures;
}
