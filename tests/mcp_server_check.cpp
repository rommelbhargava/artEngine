#include <art/mcp-server/Server.hpp>
#include <cassert>
#include <filesystem>
#include <string>
int main(){
    art::engine_runtime::HeadlessService runtime;
    art::mcp::Server server(runtime,{std::filesystem::current_path()});
    const auto init=server.Handle(R"({"jsonrpc":"2.0","id":1,"method":"initialize"})"); assert(init&&init.Value().find("stdio-lines")!=std::string::npos);
    const auto grid=server.Handle(R"({"jsonrpc":"2.0","id":2,"method":"art/material-grid"})"); assert(grid&&grid.Value().find("\"created\":25")!=std::string::npos);
    const auto inspect=server.Handle(R"({"jsonrpc":"2.0","id":3,"method":"art/inspect"})"); assert(inspect&&inspect.Value().find("\"entities\":25")!=std::string::npos);
    const auto denied=server.Handle(R"({"jsonrpc":"2.0","id":4,"method":"art/import","path":"C:/outside/not-a-gltf"})"); assert(denied&&denied.Value().find("outside an allowed root")!=std::string::npos);
    const auto unknown=server.Handle(R"({"jsonrpc":"2.0","id":5,"method":"nope"})"); assert(unknown&&unknown.Value().find("unknown MCP method")!=std::string::npos);
    return 0;
}
