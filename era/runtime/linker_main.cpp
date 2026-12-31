#include "../bridge.h"
#include "../rule_api.h"
#include "era_schema.h"

#include <cstdio>
#include <cstring>

int main(int argc, char** argv)
{
    if (argc != 2 && argc != 3) {
        std::fprintf(stderr, "Usage: EraLink PACK [PROFILE_TEXT]\n");
        return 2;
    }
    const char* profile = argc == 3 ? argv[2] : "";
    Era::Rules::Api runtime{};
    Era::Error error{};
    if (!Era::Rules::openRules(Era::schemaId, sizeof runtime, argv[1], profile, unsigned(std::strlen(profile)), &runtime, &error)) {
        std::fprintf(stderr, "%s\n", error.text);
        return 1;
    }
    runtime.close(runtime.session);
    return 0;
}
