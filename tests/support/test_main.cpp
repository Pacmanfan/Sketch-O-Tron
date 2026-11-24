#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "test.h"

namespace sot_test {

namespace {
Case* g_head = nullptr;
bool g_failed = false;
std::string g_messages;

std::string xmlEscape(const std::string& s) {
    std::string o;
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            default: o += c;
        }
    }
    return o;
}
}  // namespace

Registrar::Registrar(const char* name, const char* file, void (*fn)()) {
    Case* c = new Case{name, file, fn, nullptr};
    // Append, so cases run in definition order within a file.
    if (!g_head) {
        g_head = c;
    } else {
        Case* t = g_head;
        while (t->next) t = t->next;
        t->next = c;
    }
}

void fail(const char* file, int line, const std::string& message) {
    g_failed = true;
    const char* base = strrchr(file, '/');
    std::string m = std::string(base ? base + 1 : file) + ":" + std::to_string(line) + ": " + message;
    fprintf(stderr, "    %s\n", m.c_str());
    g_messages += m + "\n";
}

bool currentFailed() { return g_failed; }

}  // namespace sot_test

int main(int argc, char** argv) {
    using namespace sot_test;
    std::vector<std::string> filters;
    bool list = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--list")) list = true;
        else filters.push_back(argv[i]);
    }
    struct Result {
        std::string name, messages;
        double seconds;
        bool failed;
    };
    std::vector<Result> results;
    int failed = 0;
    for (Case* c = g_head; c; c = c->next) {
        bool selected = filters.empty();
        for (const auto& f : filters)
            if (strstr(c->name, f.c_str())) selected = true;
        if (!selected) continue;
        if (list) {
            printf("%s\n", c->name);
            continue;
        }
        g_failed = false;
        g_messages.clear();
        auto t0 = std::chrono::steady_clock::now();
        c->fn();
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        printf("%s %s (%.3fs)\n", g_failed ? "FAIL" : "PASS", c->name, secs);
        fflush(stdout);
        if (g_failed) failed++;
        results.push_back({c->name, g_messages, secs, g_failed});
    }
    if (list) return 0;
    printf("\n%zu test(s), %d failed\n", results.size(), failed);

    if (const char* junit = getenv("PROJECT_TEST_JUNIT")) {
        if (FILE* f = fopen(junit, "w")) {
            const char* exe = strrchr(argv[0], '/');
            fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<testsuite name=\"%s\" tests=\"%zu\" failures=\"%d\">\n",
                    exe ? exe + 1 : argv[0], results.size(), failed);
            for (const auto& r : results) {
                fprintf(f, "  <testcase name=\"%s\" time=\"%.3f\"", xmlEscape(r.name).c_str(), r.seconds);
                if (r.failed) fprintf(f, ">\n    <failure message=\"failed\">%s</failure>\n  </testcase>\n", xmlEscape(r.messages).c_str());
                else fprintf(f, "/>\n");
            }
            fprintf(f, "</testsuite>\n");
            fclose(f);
        }
    }
    if (results.empty()) {
        fprintf(stderr, "no test matched\n");
        return 4;
    }
    return failed ? 1 : 0;
}
