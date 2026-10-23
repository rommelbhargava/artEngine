#include <art/asset-core/AssetRegistry.hpp>
#include <art/engine-command/CommandProcessor.hpp>
#include <art/scene-core/Scene.hpp>
#include <iostream>
#include <string>
int main(int argc,char** argv){
    art::asset::AssetRegistry assets;art::scene::Scene scene;art::command::CommandProcessor processor(assets,scene);
    if(argc==1){std::cout<<"{\"ok\":true,\"usage\":\"--material-grid N | --feature NAME on|off\"}\n";return 0;}
    art::command::Command command;command.id=1;
    if(std::string(argv[1])=="--material-grid"&&argc==3){
        const auto n=std::stoul(argv[2]);command.payload=art::command::CreateMaterialGridCommand{"material",static_cast<std::uint32_t>(n),static_cast<std::uint32_t>(n),2.f,{}};
    } else if(std::string(argv[1])=="--feature"&&argc==4){
        command.payload=art::command::SetFeatureCommand{argv[2],std::string(argv[3])=="on"};
    } else {std::cerr<<"{\"ok\":false,\"error\":\"invalid arguments\"}\n";return 2;}
    const auto result=processor.Execute(command);
    if(!result){std::cerr<<"{\"ok\":false,\"error\":\""<<result.GetError().message<<"\"}\n";return 1;}
    std::cout<<"{\"ok\":true,\"undo_depth\":"<<processor.UndoDepth()<<"}\n";return 0;
}
