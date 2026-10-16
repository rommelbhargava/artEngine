# rhi

Status: RHI-001 initial contract implemented. Layer: 2. Target: `art_rhi` (`art::rhi`), linked only to core; diagnostics remains permitted. Public headers are Types.hpp, Device.hpp and Validation.hpp under include/art/rhi/.

## Scope and ownership

This is a backend-neutral resource/transfer foundation, with no native graphics or QHWI types. It defines device and command-list adapter interfaces, typed buffer/texture/queue handles, capability descriptions, host buffer access and queue completion timelines. Shared validators compile into art_rhi. There is no production device factory or GPU backend in this ticket. Shader, pipeline, descriptors, draw/dispatch, texture transfer regions, swapchain presentation, samplers and ray tracing require subsequent contract extensions and backend validation; declaring queue types or resource usage bits does not provide those commands.

The application uniquely owns an IDevice supplied by an adapter. The device owns native resources and queue timelines. Handles borrow identity and must validate domain, index and generation against the owning device registry; default, stale and foreign handles return NotFound. Typed handles prevent buffer/texture confusion at compile time. Queue handles remain valid until device destruction. Capabilities are immutable for the device lifetime and returned by reference. Zero/false/empty capability fields imply no support. FormatSupport has one record per format, listing usages that may be requested together; adapters additionally validate unsupported native combinations and budgets.

CreateBuffer/CreateTexture synchronously consume descriptions and return device-owned identities. Destroy invalidates public identity immediately; native storage stays retained while submitted work references it. Recorded but unsubmitted lists borrow live identities, so submission must reject resources destroyed before Submit. Command-list destruction after successful submission releases its CPU owner; the device must retain submitted command storage until completion. The device must outlive every command-list object. Device teardown joins/drains submitted native work before native storage release, or performs backend-defined lost-device teardown; destructors must not throw. Call WaitIdle explicitly to obtain teardown errors.

## Recording and submission

CreateCommandList produces Initial state for its queue. Begin: Initial to Recording; End: Recording to Executable; Reset: Initial or Executable to Initial, or Pending to Initial only after its completion fence. Invalid state calls return InvalidArgument. CopyBuffer and barriers require Recording. A list may appear only once in a submission and must belong to that exact queue/device. Successful Submit transfers executable lists to Pending and returns a positive, monotonically increasing per-queue FencePoint; validation failure must not submit any work. Device loss during native submission may leave execution indeterminate; submitted references must remain retained until lost-device teardown. Completed lists remain Pending until Reset. Concurrent reuse/reset while in flight is invalid.

Submit validates the entire command/wait array before native side effects, requires at least one list, and retains native resource/command references until completion. Host arrays are borrowed only during the call. Wait points must be valid previously issued points from the same device (cross-queue waits allowed); future/unissued points return InvalidArgument. Backends may return Unsupported for unavailable queue types, barriers or cross-queue waits. Submission order on each queue is preserved. A queue does not imply a distinct physical engine. Timeline exhaustion returns Unsupported before submission rather than recycling values.

Resource states are explicit declarations. Buffer barriers cover the whole buffer; texture barriers cover all subresources. Undefined is valid only as an old/discarded state; legal states depend on resource usage, format and backend support. The caller supplies correct old states and cross-queue synchronization. Adapters validate what they can and must return Unsupported when requested transitions cannot be expressed safely. Shared buffer-copy validation checks nonzero ranges, required usage, overflow-safe bounds and same-buffer overlap; it checks handle shape, not ownership. Adapters must also check liveness, alignment and state. No implicit render-graph scheduling or hazard inference occurs here.

## Host access and synchronization

WriteBuffer requires Upload memory; ReadBuffer requires Readback memory. Adapters validate offset plus span size without integer overflow. Spans are borrowed only during each call; writes are copied/flushed before return and reads are invalidated/copied before return. The caller waits for all conflicting GPU accesses before host access and orders writes before submitting consumers. No persistent mapping or coherent-memory assumption is exposed.

CompletedValue returns the queue's observed completed timeline value (zero initially). Wait returns true on completion, false on timeout and an Error on failure. A zero timeout polls; negative timeout is InvalidArgument. WaitIdle covers all previously submitted work on the device. These operations do not imply application-level rendering success.

Device methods, resource creation/destruction, submission and fence polling/waits are externally serialized per device. Each command list is externally serialized; separate lists may record concurrently provided resource lifetimes remain stable and no device destruction/resource destruction races recording. No callback or hidden worker lifecycle is imposed by the interface. Applications must not destroy a device concurrently with any operation.

## Errors and validation

InvalidArgument identifies malformed descriptors/ranges/state/arrays; NotFound identifies invalid resource identities; Unsupported identifies unavailable advertised features, limits or backend combinations; OutOfMemory identifies native allocation failure. DeviceLost is terminal: after observing it, further work/submission/wait calls return DeviceLost and the owner recreates a device. Capability inspection remains available; destructors still release CPU ownership and perform best-effort native teardown. Error messages/context should identify operation/resource/backend detail without exposing native types in the public API.

Expected backend/runtime failures return Result. Standard C++ allocation exceptions may still propagate under the core allocation caveat; adapter factories and native allocation paths should translate recoverable native out-of-memory results. Shared validators implement structural/capability checks only. They do not simulate a driver, validate GPU synchronization or guarantee device availability.

[Validation evidence](../../docs/rhi-validation.md) · [Backlog](../../TASKS.md) · [QHWI decision](../../docs/adr/ADR-004-provisional-qhwi.md)
