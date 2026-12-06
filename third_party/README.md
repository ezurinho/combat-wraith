# Vendored third-party code

| Project | Version | License |
| --- | --- | --- |
| Dear ImGui | 1.90 WIP (from the LianFlow kit, with its `imgui_settings.h`) | MIT, see `imgui/LICENSE.txt` |
| nlohmann/json | v3.11.3 | MIT; vendored as the single header `nlohmann/json.hpp` |

Both are vendored offline on purpose: `build.bat` must work without a network.
No upstream git history is kept here, so the version above is the only pin; when
either project is refreshed, update this file and the version in the root
README in the same commit.
