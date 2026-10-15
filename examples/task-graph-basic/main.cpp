#include <art/task-executors/SequentialExecutor.hpp>
#include <array>
#include <iostream>

int main() {
    using namespace art;
    using namespace art::task;
    TaskGraph graph;
    auto prepare = graph.AddTask("prepare");
    auto consume = graph.AddTask("consume");
    if (!prepare || !consume) return 1;
    if (!graph.AddDependency(prepare.Value(), consume.Value())) return 2;
    auto compiled = graph.Compile();
    if (!compiled) return 3;
    int value = 0;
    bool consumed = false;
    std::array<TaskBinding, 2> bindings{{
        {prepare.Value(), [&] { value = 1; return Result<void>::Success(); },
            [&] { value *= 7; return Result<void>::Success(); },
            [&] { value = 0; return Result<void>::Success(); }},
        {consume.Value(), {}, [&] {
            consumed = value == 7;
            return consumed ? Result<void>::Success() :
                Result<void>::Failure(Error(ErrorCode::InvalidArgument, "Unexpected value"));
        }, {}}
    }};
    auto report = SequentialExecutor{}.Run(compiled.Value(), bindings);
    if (!report || !report.Value().Succeeded() || !consumed || value != 0) return 4;
    std::cout << "Prepared, consumed and cleaned up sequentially.\n";
    return 0;
}
