# Map Reports

**Capture a level bug while you’re looking at it.** Map Reports is an Unreal Editor plugin that saves the viewport, camera pose, marked-up screenshot and selected prop in one local folder. Hand the folder to a teammate or let a coding agent read the JSON.

[Download v1.1.0 source](https://github.com/b7216309-jpg/MapReports/releases/download/v1.1.0/MapReports-1.1.0-Source.zip) · [Install](#install-on-windows) · [Example report](docs/example/report.md) · [JSON](docs/example/report.json) · [MIT](LICENSE)

![Map Reports window with a tagged cargo crate and a red ellipse marking the gap under it](docs/report-window.png)

## Install on Windows

Tested with **Unreal Engine 5.9.0** (build 61469031), **Windows x64**, MSVC 14.44 and the Windows 11 SDK 10.0.26100. Other engine versions and operating systems are untested.

1. Install Unreal Engine and the Visual Studio C++ toolchain for Unreal development. Close the editor for the project you want to use.
2. Extract the [source release](https://github.com/b7216309-jpg/MapReports/releases/tag/v1.1.0) into your project’s `Plugins` folder. Check that the descriptor is at `Plugins/MapReports/MapReports.uplugin`. If you cloned this repository, the repository root is the plugin folder.
3. Open PowerShell in `Plugins\MapReports` and run the local build.

```powershell
.\Build.ps1
```

For a custom engine location, pass the directory that contains the `Engine` folder.

```powershell
.\Build.ps1 -EngineRoot 'D:\Unreal\UE_5.9'
```

4. Reopen the project. Look for **Tools → Report Map Issue**. If it’s missing, check **Edit → Plugins → Map Reports** and restart after enabling it.

The script uses UnrealBuildTool to compile a Win64 Development Editor module in a temporary project under `Intermediate/BuildHost`. It copies the module and manifests to `Binaries/Win64`. Rebuild after changing engine builds. For a C++ project you can also build your normal Editor target with the plugin enabled.

## Capture a report

| Action | Control |
| --- | --- |
| Show the prop at the center of the view | **Ctrl + Alt + F8** or **Tools → Show Prop Names** |
| Capture the active level viewport | **Ctrl + Alt + F9** or **Tools → Report Map Issue** |
| Tag the center prop after capture | **Identify prop** |
| Pick a different prop in an editor capture | **Pick in image**, then click the prop |
| Mark a problem | Drag a **Rectangle** or **Ellipse**. Hold **Shift** through release for a square or circle. |
| Find past reports | **Tools → Open Map Reports Folder** |

With prop names enabled, capture automatically tags the center prop. A cyan ring identifies the target. Red shapes mark areas to inspect. Use **Remove prop** to clear the target, or **Undo** and **Clear all** to change the red shapes.

Add a note about the expected result and click **Validate report**. A note, a mark or a target is enough to save. **Copy path** on the confirmation copies the JSON path. Closing the draft without validating discards it.

### Editor and Play behavior

- **Editor** uses the viewport’s selection data, including selectable props without collision. Click a prop in the frozen screenshot even after moving the camera. Press **G** before capture if editor icons obscure the view.
- **Play → Selected Viewport** uses the first blocking visibility hit along the camera’s forward direction, up to 10 km away. It ignores the player pawn. Check the displayed name because surfaces without visibility collision can be skipped. Use **Shift + F1** if you need to release the mouse. Picking elsewhere in the image is editor-only.

## What gets saved

Each validated report has a unique directory in `<Project>/Saved/MapReports/`. Open the [example summary](docs/example/report.md) or inspect the files below.

| [Original](docs/example/original.png) | [Marked](docs/example/marked.png) |
| --- | --- |
| ![Original viewport capture](docs/example/original.png) | ![The same view with the target and problem area marked](docs/example/marked.png) |

[**report.json**](docs/example/report.json) is written last. A reader can look for this file to find completed reports, then sort by `captured_utc`. Reports start with `status` set to `open`.

- Camera and player locations use Unreal centimeters. Rotations use degrees. The player location is present when a pawn is available in Play.
- Each annotation is a bounding box in original image pixels, measured from the top left. X increases to the right and Y increases down. Red shapes do not imply a world-space position.
- Optional `target_prop` identifies one actor by label, class, path and location. The GUID, mesh asset, component, instance index and Play hit point are included when available. Play paths can refer to a temporary world. Match the label, mesh and coordinates against the source map.

### Example agent request

> Read the newest open report in Saved/MapReports. Compare marked.png with original.png. Use the map, camera pose and target_prop in report.json to find the actor. Explain the issue and suggest a fix before editing the level.

Reports stay local. The plugin does not contact an AI service or upload project data. Share the entire report folder if the recipient cannot access your computer. Review project names, asset paths, notes and images before sharing publicly. Back up important reports before clearing `Saved`.

## Scope and troubleshooting

- Use the main level viewport or single-player Play in the selected viewport. Standalone games, split screen, packaged builds and separate game windows are outside the plugin’s scope.
- The capture is the viewport render. Slate overlays and menus are excluded. The image limit is 40 megapixels and 16,384 pixels per side.
- If Unreal reports an incompatible module, close the editor and rebuild against that project’s engine installation. Use a short path if the Windows toolchain reports a path length error.

## Contributing and license

See the [contribution guide](CONTRIBUTING.md) for a manual test checklist. [Report a plugin bug](https://github.com/b7216309-jpg/MapReports/issues/new?template=bug.md).

The original plugin code is [MIT licensed](LICENSE). Unreal Engine is a separate dependency under [Epic’s terms](https://www.unrealengine.com/eula/unreal). The source release contains no Unreal Engine code or editor binaries.

Map Reports uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.

Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.
