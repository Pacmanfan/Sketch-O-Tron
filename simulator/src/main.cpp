// Sketch-O-Tron desktop simulator — entry point.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "sim/simulator.h"
#include "sim/tools.h"

using namespace sot;

static void usage() {
    printf(
        "Sketch-O-Tron simulator\n\n"
        "  sketch-o-tron-sim [options]                    run the simulator (touchscreen + virtual Etch A Sketch)\n"
        "      --data DIR          storage directory (default: sim-data)\n"
        "      --card DIR          directory used as a memory card: artwork, jobs and\n"
        "                          scratch files are stored there (default: no card)\n"
        "      --port N            serve the browser interface on http://127.0.0.1:N (default 8080, 0 = off)\n"
        "      --speed X           simulation speed factor (0.25 .. 64)\n"
        "      --wifi              start with the access point (browser interface) enabled\n"
        "      --skip-setup        skip the first-run setup wizard\n"
        "      --full              start in the full interface instead of the simple mode\n"
        "      --embedded-limits   apply the ESP32 resource limits\n"
        "      --no-workbench      touchscreen window only\n"
        "      --headless          no windows (browser interface only)\n"
        "  sketch-o-tron-sim convert --image FILE --profile NAME --out DIR [--set key=value]... [--embedded-limits]\n"
        "  sketch-o-tron-sim screenshots --out DIR [--gallery DIR]\n"
        "                                                 save PNGs of every touchscreen screen (full and simple mode;\n"
        "                                                 with a gallery bundle folder also the gallery)\n"
        "  sketch-o-tron-sim looks --out DIR              the simple mode's looks on the samples (path PNGs, looks.tsv)\n"
        "  sketch-o-tron-sim motionbus --out DIR [--speed U/S] [--rate N] [--overhead US]\n"
        "                                                 V3: every look through the MCP23017 backend on the modeled bus\n"
        "  sketch-o-tron-sim bench --images DIR --out FILE.md   measure conversion for every profile\n"
        "  sketch-o-tron-sim profiles                     list the built-in conversion profiles\n");
}

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    auto value = [&](const char* name, const std::string& def) {
        for (size_t i = 0; i + 1 < args.size(); i++)
            if (args[i] == name) return args[i + 1];
        return def;
    };
    auto flag = [&](const char* name) {
        for (const auto& a : args)
            if (a == name) return true;
        return false;
    };
    if (flag("--help") || flag("-h")) {
        usage();
        return 0;
    }
    const std::string mode = !args.empty() && args[0][0] != '-' ? args[0] : "run";
    if (mode == "profiles") {
        for (const auto& p : builtinProfiles()) printf("%-22s %s + %s\n", p.name.c_str(), algorithmLabel(p.algorithm()), styleLabel(p.style()));
        return 0;
    }
    if (mode == "convert") {
        std::vector<std::string> overrides;
        for (size_t i = 0; i + 1 < args.size(); i++)
            if (args[i] == "--set") overrides.push_back(args[i + 1]);
        if (value("--image", "").empty()) {
            usage();
            return 2;
        }
        return toolConvert(value("--image", ""), value("--profile", "Photograph"), overrides, value("--out", "convert-out"), flag("--embedded-limits"));
    }
    if (mode == "screenshots") {
        std::string out = value("--out", "screenshots");
        int n = toolScreenshots(out, out + "/.data", nullptr, value("--gallery", ""));
        printf("%d screenshot(s) written to %s\n", n, out.c_str());
        return n > 0 ? 0 : 1;
    }
    if (mode == "bench") return toolBench(value("--out", "bench.md"), value("--images", "tests/image_regression/images"));
    if (mode == "looks") return toolLooks(value("--out", "looks")) > 0 ? 0 : 1;
    if (mode == "motionbus")
        return toolMotionBus(value("--out", "motionbus"), atof(value("--speed", "120").c_str()), atof(value("--rate", "1000").c_str()),
                             atoi(value("--overhead", "30").c_str())) > 0 ? 0 : 1;
    if (mode != "run") {
        usage();
        return 2;
    }

    SimOptions opt;
    opt.dataDir = value("--data", "sim-data");
    opt.cardDir = value("--card", "");
    opt.headless = flag("--headless");
    int port = atoi(value("--port", "8080").c_str());
    opt.httpPort = port > 0 ? port : -1;
    opt.embeddedLimits = flag("--embedded-limits");
    opt.workbench = !flag("--no-workbench");
    opt.skipWizard = flag("--skip-setup");
    opt.fullMode = flag("--full");
    Simulator sim(opt);
    Status st = sim.start();
    if (!st.ok()) {
        fprintf(stderr, "start failed: %s\n", st.message.c_str());
        return 1;
    }
    sim.setSpeed(atof(value("--speed", "1").c_str()));
    if (flag("--wifi") && sim.server()) {
        Status net = sim.app().setNetworkEnabled(true);
        if (!net.ok()) fprintf(stderr, "Wi-Fi: %s\n", net.message.c_str());
    }
    printf("Sketch-O-Tron simulator %s\n  storage: %s\n", sim.app().version(), opt.dataDir.c_str());
    if (sim.server()) printf("  browser interface: http://127.0.0.1:%d/ (enable Wi-Fi in the simulator's Settings to accept connections)\n", sim.server()->port());
    fflush(stdout);
    return sim.run();
}
