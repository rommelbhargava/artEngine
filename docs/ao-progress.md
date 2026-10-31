# REN-003 implementation progress

REN-003 is in progress; its overall acceptance criteria remain open.

Implementation order:

1. Done: reusable R32 linear depth from the stable prepass, including GPU
   readback and camera rotation. Downtown at 1280x720: 239 frames, 12 seconds,
   yaw 16.6997 radians, shadows enabled, zero invalid depth pixels. Sponza GPU
   validation: two resizes, zero invalid depth pixels and no D3D12 errors after
   restoring the readback copy's ShaderRead state. Seven focused checks pass.
2. Done: shared AO output and explicit Off/SSAO routing, live radius/strength/bias
   controls, AO-only debug view, and GPU Off/SSAO/Off validation. See
   [ambient-occlusion.md](ambient-occlusion.md) for evidence and limitations.
   Follow-up: corrected scale-dependent normal rejection that made Downtown's
   1080p AO image nearly white, decorrelated sample rotation, and added a
   city-scale radius/bias preset to its launcher.
3. Integrate upstream XeGTAO, retaining its license and pinning its revision.
4. Verify view-space reconstruction, camera motion, resizing, and mode switching.
   Close REN-003 only after visual checks pass.

The Vulkan startup experiment is saved separately in the Git stash named
`WIP QHWI Vulkan startup investigation before AO`. It is not part of AO work.
