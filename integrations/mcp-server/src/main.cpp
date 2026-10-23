#include <art/mcp-server/Server.hpp>
#include <filesystem>
#include <iostream>
#include <string>
int main(){art::engine_runtime::HeadlessService runtime;art::mcp::Server server(runtime,{std::filesystem::current_path()});std::string line;while(std::getline(std::cin,line)){const auto response=server.Handle(line);if(response)std::cout<<response.Value()<<'\n'<<std::flush;else std::cout<<"{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32700,\"message\":\"request parse failure\"}}\n"<<std::flush;}}
