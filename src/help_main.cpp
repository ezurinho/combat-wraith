#include "flags.hpp"
#include "usage.hpp"

#include <cstdio>

#ifndef WRAITH_VERSION
#define WRAITH_VERSION "dev"
#endif

int main(int argc, char** argv)
{
    wraith::cli::Flags flags;
    if (!wraith::cli::parseFlags(argc, argv, flags)) {
        app::printUsage();
        return 2;
    }
    if (flags.help) {
        app::printUsage();
        return 0;
    }
    if (flags.version) {
        std::printf("combat-wraith %s\n", WRAITH_VERSION);
        return 0;
    }
    app::printUsage();
    return 2;
}
