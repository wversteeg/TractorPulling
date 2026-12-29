# The store page

What Google Play shows of the game, in English and Dutch, to fill in by hand
in the Play Console under "Store presence > Main store listing" (Dutch there as a
translation). Nothing here goes into the game.

| in the Play Console | here | Google's limit |
|---|---|---|
| App name | `<language>/title.txt` | 30 characters |
| Short description | `<language>/short_description.txt` | 80 characters |
| Full description | `<language>/full_description.txt` | 4,000 characters |
| App icon | `../app/godot/icons/icon.png` | 512 x 512 px |
| Feature graphic | `feature_graphic.jpg` | 1,024 x 500 px |
| Phone screenshots | `<language>/screenshots/`, in the order of their numbers | 2 to 8 |

Once the build shows ads (`ad_free_included=false`), put
`<language>/ads_paragraph.txt` at the end of the full description. Not before:
the closed test has no ads and sells nothing.

After a change to how the game looks, take the pictures again:

    scripts/store_pictures.sh /path/to/godot

The screenshots are 16:9, not as wide as a phone's screen (19.5:9): Google
takes at most 2:1, and asks a game for at least three in 16:9.

The icon is made by `app/godot/tools/make_icons.gd`. The angles are in `app/godot/tests/shots/store.cfg`, the menus in
`app/godot/tests/store_screens.gd`. `scripts/check_store.py` checks the
limits; CI runs it.
