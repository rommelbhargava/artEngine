#include <art/mcp-server/Server.hpp>
#include <art/engine-command/CommandProcessor.hpp>
#include <algorithm>
#include <cctype>
namespace art::mcp {
namespace {
Error Failure(const char* message) { return Error(ErrorCode::InvalidArgument, message); }
std::string JsonEscape(std::string value) { std::string out; for (const char c : value) { if (c == '\\' || c == '"') out += '\\'; if (c == '\n') out += "\\n"; else out += c; } return out; }
std::string Id(std::string_view request) { const auto key=request.find("\"id\""); if(key==std::string_view::npos)return "null"; const auto colon=request.find(':',key); auto b=colon+1; while(b<request.size()&&std::isspace(static_cast<unsigned char>(request[b])))++b; auto e=b; if(b<request.size()&&request[b]=='"'){++e;while(e<request.size()&&request[e]!='"')++e;return '"'+std::string(request.substr(b+1,e-b-1))+'"';} while(e<request.size()&&std::isdigit(static_cast<unsigned char>(request[e])))++e; return std::string(request.substr(b,e-b)); }
std::string StringField(std::string_view request,std::string_view name) { const auto key=request.find('"'+std::string(name)+'"'); if(key==std::string_view::npos)return {}; const auto colon=request.find(':',key); const auto quote=request.find('"',colon+1); if(quote==std::string_view::npos)return {}; const auto end=request.find('"',quote+1); return end==std::string_view::npos?std::string{}:std::string(request.substr(quote+1,end-quote-1)); }
bool BoolField(std::string_view request,std::string_view name) { const auto key=request.find('"'+std::string(name)+'"'); if(key==std::string_view::npos)return false; const auto value=request.find("true",request.find(':',key)); return value!=std::string_view::npos&&value<request.find_first_of(",}",value); }
std::string ErrorResponse(std::string_view id,const Error& error) { return "{\"jsonrpc\":\"2.0\",\"id\":"+std::string(id)+",\"error\":{\"code\":-32000,\"message\":\""+JsonEscape(error.message)+"\"}}"; }
}
Server::Server(engine_runtime::HeadlessService& runtime,std::vector<std::filesystem::path> roots):runtime_(runtime){for(auto& root:roots)allowed_roots_.push_back(std::filesystem::weakly_canonical(root));}
bool Server::AllowedPath(const std::filesystem::path& path) const { const auto candidate=std::filesystem::weakly_canonical(path); return std::any_of(allowed_roots_.begin(),allowed_roots_.end(),[&](const auto& root){const auto relative=candidate.lexically_relative(root);const auto text=relative.generic_string();return !text.empty()&&text!="."&&text.rfind("..",0)!=0;}); }
Result<std::string> Server::Handle(std::string_view request) {
    const auto id=Id(request); const auto method=StringField(request,"method"); if(method.empty())return Result<std::string>::Failure(Failure("JSON-RPC method is required"));
    if(method=="initialize"||method=="tools/list")return Result<std::string>::Success("{\"jsonrpc\":\"2.0\",\"id\":"+id+",\"result\":{\"transport\":\"stdio-lines\",\"tools\":[\"inspect\",\"import\",\"material-grid\",\"feature\",\"capture\",\"undo\"]}}");
    if(!runtime_.running()){auto started=runtime_.Start();if(!started)return Result<std::string>::Success(ErrorResponse(id,started.GetError()));}
    if(method=="art/inspect"){const auto snapshot=runtime_.Inspect();if(!snapshot)return Result<std::string>::Success(ErrorResponse(id,snapshot.GetError()));const auto& s=snapshot.Value();return Result<std::string>::Success("{\"jsonrpc\":\"2.0\",\"id\":"+id+",\"result\":{\"entities\":"+std::to_string(s.entity_count)+",\"assets\":"+std::to_string(s.asset_count)+",\"undo\":"+std::to_string(s.undo_depth)+"}}");}
    if(method=="art/undo"){auto result=runtime_.UndoLast();return Result<std::string>::Success(result?"{\"jsonrpc\":\"2.0\",\"id\":"+id+",\"result\":{}}":ErrorResponse(id,result.GetError()));}
    command::Command command{.id=id=="null"?0:std::stoull(id)};
    if(method=="art/import"){const std::filesystem::path path(StringField(request,"path"));if(!AllowedPath(path))return Result<std::string>::Success(ErrorResponse(id,Failure("import path is outside an allowed root")));command.payload=command::ImportCommand{path.string()};}
    else if(method=="art/material-grid")command.payload=command::CreateMaterialGridCommand{};
    else if(method=="art/feature")command.payload=command::SetFeatureCommand{StringField(request,"name"),BoolField(request,"enabled")};
    else if(method=="art/capture")command.payload=command::CaptureCommand{StringField(request,"label")};
    else return Result<std::string>::Success(ErrorResponse(id,Failure("unknown MCP method")));
    const auto result=runtime_.Execute(command);if(!result)return Result<std::string>::Success(ErrorResponse(id,result.GetError()));return Result<std::string>::Success("{\"jsonrpc\":\"2.0\",\"id\":"+id+",\"result\":{\"created\":"+std::to_string(result.Value().created_entities.size())+"}}");
}
} // namespace art::mcp
