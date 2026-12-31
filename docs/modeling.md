# Modeling

Select an EditableMesh node and the toolbar appears above the 3D view.

| Key | Action |
| --- | --- |
| `1` / `2` / `3`, `Tab` | Vertex / edge / face mode, object mode |
| `G` / `R` / `S` | Move / rotate / scale |
| `E` | Extrude |
| `I` | Inset |
| `Ctrl+B` | Bevel edges or vertices |
| `Ctrl+R` | Loop cut |
| `K` | Knife |
| `F` | Fill |
| `M` | Merge |
| `Y` | Split |
| `Shift+D` | Duplicate |
| `X`, `Ctrl+X` | Delete, dissolve |
| `A`, `Ctrl+I`, `L` | All / none, invert, linked under the mouse |
| `Alt+Click`, `Ctrl+Alt+Click` | Edge loop, edge ring |
| `Alt+Z` | X-Ray |

Edit > Keyboard Shortcuts has the full list.

While moving something:

* `X`, `Y`, `Z` lock to an axis. Press twice for the local axis
* `Shift+X`, `Y`, `Z` lock to a plane
* Type a number for an exact distance
* Hold `Ctrl` to turn snapping on or off
* Click to confirm, `Escape` to cancel

## Knife

![Knife](images/knife.png)

Press `K` and click where you want to cut, then press `Enter`. `Ctrl` snaps to the middle of an edge. Right click to start another line.

It only cuts faces you can see. If the last point is in the middle of a face, that last bit is thrown away, so end on an edge or a vertex.

## Bevel

![Bevel](images/bevel.png)

`Ctrl+B` bevels edges, or corners if you're in vertex mode. Scroll to add segments.

## Extrude and inset

![Extrude](images/extrude.png)

`E` to extrude, `I` to inset. With several faces selected, press `I` a second time to inset them separately.

## Auto Merge

Off by default. When it's on, vertices you move snap to other vertices nearby and get merged when you click.

## Mirror

Edit > Mirror mirrors the mesh on X, Y or Z while you work on one side. Use Apply when you want to edit both halves.
