#include <art/engine-runtime/Runtime.hpp>
#include <art/engine-runtime/HeadlessService.hpp>
#include <cassert>
#include <vector>
int main(){using namespace art::engine_runtime;std::vector<int> events;Runtime runtime({
    {"assets",[&]{events.push_back(1);return art::Result<void>::Success();},[&]{events.push_back(-1);}},
    {"renderer",[&]{events.push_back(2);return art::Result<void>::Failure(art::Error{art::ErrorCode::InvalidArgument,"fixture"});},[&]{events.push_back(-2);}}
});
    const bool failed=!runtime.Start()&&runtime.state()==State::Faulted;
    assert(failed);assert((events==std::vector<int>{1,2,-1}));
    assert(runtime.Stop()&&runtime.state()==State::Stopped);
    events.clear();Runtime ok({{"a",[&]{events.push_back(1);return art::Result<void>::Success();},[&]{events.push_back(-1);}},
        {"b",[&]{events.push_back(2);return art::Result<void>::Success();},[&]{events.push_back(-2);}}});
    assert((ok.Start()&&ok.state()==State::Running)); assert(ok.QueueCommand([&]{events.push_back(3);return art::Result<void>::Success();}));
    assert((events==std::vector<int>{1,2})); assert(ok.ProcessSafePoint()); assert((events==std::vector<int>{1,2,3}));
    assert(ok.Stop());assert((events==std::vector<int>{1,2,3,-2,-1}));
    events.clear(); Runtime headless({{"cpu",[&]{events.push_back(4);return art::Result<void>::Success();},[&]{events.push_back(-4);}},
        {"gpu",[&]{events.push_back(5);return art::Result<void>::Success();},[&]{events.push_back(-5);},true}}, Options{true});
    assert((headless.Start()&&events==std::vector<int>{4})); assert((headless.Stop()&&events==std::vector<int>{4,-4}));
    HeadlessService service;
    assert(service.Start());
    art::command::Command grid{1, art::command::CreateMaterialGridCommand{}};
    assert(service.Execute(grid));
    const auto snapshot = service.Inspect();
    assert(snapshot && snapshot.Value().entity_count == 25 && snapshot.Value().undo_depth == 1);
    assert(service.UndoLast());
    assert(service.Inspect().Value().entity_count == 0);
    assert(service.Stop());
    return 0;}
