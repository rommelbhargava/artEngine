# D3D12-001 device probe validation

The Windows-only `art_d3d12_adapter` privately links the toolchain-supplied D3D12, DXGI and DXGUID libraries. Its public probe API contains only engine value types; it exposes no COM, DXGI, D3D12 or window handles.

On 2026-10-16, the GPU test configured and built with the Windows SDK 10.0.22621.0 and Visual Studio 2022/MSVC x64 toolchain. It selected a hardware adapter supporting D3D feature level 12.0, created a D3D12 device, direct graphics queue and zero-valued fence, then released all native objects.

```text
ctest --test-dir out/build/windows-full -C Debug -R "^d3d12\\." --output-on-failure
1/1 test passed
```

This proves only initial device/queue/fence creation. Resource ownership, upload/readback, submission, retirement, presentation, resize and rendering remain subsequent acceptance work.
