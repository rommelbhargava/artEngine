#include <art/editor/EditorModel.hpp>
#include <iostream>
int main(){art::engine_runtime::HeadlessService runtime;if(!runtime.Start())return 1;art::editor::EditorModel editor(runtime);if(!editor.CreateMaterialGrid())return 1;std::cout<<"editor hierarchy="<<editor.Hierarchy().size()<<"\n";return 0;}
