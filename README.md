# Capsule Firmware (Keil µVision)

- Toolchain: Keil MDK 5.x (ArmClang 6.x)
- Packs: ARM::CMSIS x.x.x, Keil::<Device_DFP> x.x.x
- Open `project/*.uvprojx` → Target: **Target 1** → Build.
- Source: `Src/`, headers: `Inc/`, configs: `RTE/` (auto subfolders ignored).
- Do NOT commit `*.uvoptx`, build outputs, or `RTE/_Target_*`.

## Workflow
Create feature branch → commit → push → Pull Request → review → **Squash & merge**.