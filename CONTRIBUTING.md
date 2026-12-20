# Contributing to Map Reports

Use a disposable test project and keep the module editor-only. Build instructions are in the [README](README.md#install-on-windows).

## Before a pull request

1. Open a level containing two named actors, including a static mesh with collision disabled. Toggle prop names and aim at each actor.
2. Capture the view, move the editor camera, then use **Pick in image**. Check that the selected actor still matches the screenshot.
3. Draw a rectangle and an ellipse in both drag directions. Check Shift, Undo and Clear all. Add a multiline note and validate.
4. Compare both PNGs and the metadata against the [example](docs/example/report.md). Verify that the original stays unmarked. Cancel a second draft and check that it creates no report.
5. In **Play → Selected Viewport**, aim at a visibility-blocking mesh. Verify the player location, target and impact position in JSON. End Play and toggle the overlay off.

Describe which checks you ran, your engine build and any limitations. For UI changes, include a screenshot from a public-safe sample level. Keep generated binaries, engine files and private reports out of commits. Document any changes to the report format.
