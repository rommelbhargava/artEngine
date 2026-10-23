#include <art/engine-runtime/HeadlessService.hpp>

#include <iostream>
#include <string>
#include <string_view>

namespace {
void PrintError(const art::Error& error) { std::cerr << "error: " << error.message << '\n'; }
int Run(int argc, char** argv) {
    art::engine_runtime::HeadlessService service;
    if (const auto started = service.Start(); !started) { PrintError(started.GetError()); return 1; }
    std::uint64_t id = 1;
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument(argv[i]);
        if (argument == "--inspect") {
            const auto snapshot = service.Inspect();
            if (!snapshot) { PrintError(snapshot.GetError()); return 1; }
            const auto& value = snapshot.Value();
            std::cout << "{\"entities\":" << value.entity_count << ",\"assets\":" << value.asset_count
                      << ",\"undo\":" << value.undo_depth << ",\"imports\":" << value.pending_imports
                      << ",\"captures\":" << value.captures << ",\"revision\":" << value.scene_revision << "}\n";
            continue;
        }
        if (argument == "--undo") {
            if (const auto result = service.UndoLast(); !result) { PrintError(result.GetError()); return 1; }
            continue;
        }
        art::command::Command command{.id = id++};
        if (argument == "--import" && i + 1 < argc) command.payload = art::command::ImportCommand{argv[++i]};
        else if (argument == "--material-grid" || argument == "--replay-material-grid") command.payload = art::command::CreateMaterialGridCommand{};
        else if (argument == "--feature" && i + 2 < argc) {
            const std::string name(argv[++i]); const std::string_view value(argv[++i]);
            command.payload = art::command::SetFeatureCommand{name, value == "on"};
        } else if (argument == "--capture" && i + 1 < argc) command.payload = art::command::CaptureCommand{argv[++i]};
        else { std::cerr << "usage: art_cli [--inspect] [--import URI] [--material-grid] [--feature NAME on|off] [--capture LABEL] [--undo]\n"; return 2; }
        const auto result = argument == "--replay-material-grid" ? service.Replay(command) : service.Execute(command);
        if (!result) { PrintError(result.GetError()); return 1; }
    }
    if (argc == 1) std::cout << "art_cli ready (headless runtime)\n";
    return 0;
}
}
int main(int argc, char** argv) { return Run(argc, argv); }
