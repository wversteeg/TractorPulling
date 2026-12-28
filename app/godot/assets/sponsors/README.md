# Sponsors

The companies whose logos hang along the track and ride on the sled. Every
player sees them, also with the game without ads and in the browser. They are
pictures only: nothing is fetched, counted or sent.

## Adding a sponsor

1. Put the logo here as a `.png`, about 1024 pixels wide, cut close round the
   logo, with a transparent background if it has one. A wide logo reads best.
2. Import it with mipmaps, so it stays calm from far away: open the project in
   Godot, select the logo, tick "Mipmaps > Generate" in the Import tab and
   press "Reimport". Commit the `.png.import` file with the logo.
3. Add the company to `sponsors.cfg`:

   ```ini
   [Company name]
   logo="company.png"
   background="#ffffff"
   places=["track", "sled"]
   ```

   `background` is the board's colour behind the logo (white if left out) and
   `places` where it shows (everywhere if left out).

Removing a sponsor is taking its lines and its files away again. Either way
players see it from the next version of the game on.

- **Along the track** the sponsors take turns, one banner every 10 m on both
  sides, so each gets an equal share.
- **On the sled** the first sponsor listed for it is on the back, which the
  view from behind always shows; the second on the weight box, the third on
  the sides at the back. With fewer than three they fill the rest in turn.

`scene_test.gd` checks that every sponsor listed can be shown.

## Before adding one

- Have the company's written permission to show its logo in the game.
- The game is for ages 13 and up: no alcohol, tobacco or gambling.
- Say in the Play Console that the app contains ads: a paid logo is one.

The logos belong to their companies and are not covered by the game's licence.
