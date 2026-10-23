#include <art/editor/EditorModel.hpp>
#include <cassert>
int main(){art::engine_runtime::HeadlessService runtime;assert(runtime.Start());art::editor::EditorModel editor(runtime);assert(editor.CreateMaterialGrid());assert(editor.Hierarchy().size()==25);editor.Select(editor.Hierarchy().front());assert(editor.InspectSelected());assert(editor.SetFeature("shadows",true));assert(editor.Undo());assert(editor.Hierarchy().empty());return 0;}
