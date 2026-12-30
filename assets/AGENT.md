# Create a MapWalker character in Blender

Use this guide when a player asks you to build a playable character. Work in the saved Creator Kit folder. Deliver an editable Blender project and a matching .mwc file. Keep the original Flux.blend and export_character.py intact.

## Start with the template

1. Read CharacterKit.txt and check that Flux.blend and export_character.py are present. If you only received this text, ask for the folder saved from Character > Creator Kit > Save Creator Kit.
2. Use Blender 5.3 or a compatible version. Save a copy of Flux.blend under a new character name. Avoid overwriting earlier projects and exports.
3. Use metres, Z up, facing -Y, with feet at the origin. Preserve the joint hierarchy, rest pivots and the flux_index and flux_rest properties. Edit mesh geometry in Edit Mode. Parent each replacement mesh directly to its corresponding joint.
4. Every joint numbered 0 through 11 needs visible geometry with faces. Tail joints 12 and 13 are optional. Apply modifiers. Exclude reference meshes from rendering. Set material viewport colours for each face. Textures and smooth shading do not export.
5. Keep the exported mesh within 16,000 vertices and 30,000 triangles. Include hair, clothing and accessories when measuring.

## Animate in place

Key the joint transforms. Frames 1 through 24 form one seamless walk loop. Use an end frame of 24 for walk only. For a separate run, set the end to 48 and animate frames 25 through 48 with matching foot phases. Check both loop boundaries. Keep the character centred without forward drift. The game controls speed and uses the walk at running speed when there is no run loop.

| Measurement in metres | Standing | Every animated frame |
| --- | --- | --- |
| Height | 1.60 to 2.20 | 1.40 to 2.20 |
| Width | 0.30 to 1.20 | 0.30 to 1.20 |
| Depth | 0.15 to 0.90 | 0.15 to 1.90 |
| Maximum absolute X | 0.65 | 0.65 |
| Maximum absolute Y | 0.50 | 1.05 |
| Lowest Z | -0.03 to 0.03 | -0.03 to 0.30 |
| Highest Z | 2.30 | 2.30 |

## Export and verify

Save the new project first. Run export_character.py in the Blender Text Editor with Alt+P, or run this command from the kit folder using the new project name.

```sh
blender --background "MyHero.blend" --python-exit-code 1 --python export_character.py
```

The exporter replaces the same-named .mwc beside the project. Inspect the console for rest and frame dimensions. Fix rejected geometry or animation and export again. Keep all validation enabled. If MapWalker is available, run the following with its executable path.

```sh
MapWalker.exe --check-character "MyHero.mwc"
```

In Character > Creator Kit > Import Character, open the .mwc and preview with Space, left Shift while walking, and Q/E to rotate. Enter confirms and saves the selection. Custom cycles play during unarmed forward movement in third person. The game supplies combat and other poses.

Report which files you created, which checks passed and anything you could not verify. Tell the player that the selected .mwc is automatically shared with other players in multiplayer. The Blender project stays local.
