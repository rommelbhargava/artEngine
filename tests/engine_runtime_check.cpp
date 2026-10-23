#include <art/engine-runtime/Runtime.hpp>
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
    assert(ok.Start()&&ok.state()==State::Running);assert(ok.Stop());assert((events==std::vector<int>{1,2,-2,-1}));return 0;}
