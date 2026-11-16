# Fonts and credits

English · [Русский](../../ru/guide/fonts-and-credits.md)

The engine draws text with **bitmap fonts**. The baker packs the glyphs into one texture.
The game lays out the text and turns the glyph positions into quads.

## The font file

The manifest bakes a font from a JSON file:

```text
font | monogram | bitmask | assets/monogram/monogram-bitmap.json
```

The file is one object. Each key is **one character**, and its value is the glyph's rows from top
to bottom. Each row is an integer mask in which **bit i is column i**, counted from the left, so
the lowest bit is the leftmost pixel:

```json
{
"1": [0,0,0,4,6,4,4,4,4,31,0,0],
"?": [0,0,0,14,17,16,8,4,0,4,0,0]
}
```

In the `1` above, row 9 is `31`, which is binary `11111`, so the bottom stroke is five pixels wide.
That is the format of [monogram](https://datagoblin.itch.io/monogram) by Vinícius Menézio. Use your font's own path and keep its license with the game.

The bake refuses a file it would draw wrongly:

- every glyph has the same number of rows as the first one, from 1 to 64. That is the line height;
- a row mask is an integer from 0 to 65535, so a glyph is at most 16 px wide;
- a font has 1 to 4096 glyphs, and a key is exactly one character. A control character is refused;
- the font must have a **`?`** glyph, because `?` is drawn for every character the font lacks.
  Without it the bake fails with `has no '?' glyph to draw unknown characters with`.

A glyph's width is the rightmost column it uses. Its **advance**, the distance to the next glyph,
is the width of the widest ASCII glyph plus one pixel. A wider glyph advances by its own width plus
one, so ASCII text is monospaced and a wide letter still does not overlap the next one. A glyph
with no pixels, such as the space, is not drawn and still advances.

The bake packs the glyphs into one RGBA8 texture, 32 cells in a row, and writes the `fonts` table
of the bundle next to it. monogram has 390 glyphs with a line height of 12 px, and its atlas is
224×156 px.

## Laying out and drawing text

Drawing text takes two calls, each on its own buffer:

- `layout_text(font, text, max_width, places)` decodes UTF-8 and places glyphs in font pixels,
  starting at 0,0. `\n` starts a new line. With a non-zero `max_width`, a glyph that would cross
  that width moves to the next line. The wrap breaks between **characters**, not words, so a long
  URL wraps instead of running off the screen. A character the font lacks is drawn as `?` and
  counted in `unknown`.
- `text_quads(font, places, pen, quads)` turns the places into quads. `TextPen` gives the screen
  position, a whole scale and the colour.

Both calls return counts instead of failing. `TextStats` has `placed`, `dropped` (no room left in
`places`), `unknown`, `lines` and `width`. `TextQuadStats` has `quads` and `dropped`. A buffer that
is too small loses glyphs at the end of the text and says how many, so the caller can make it
bigger instead of finding the problem by eye.

## The credits screen

The manifest stores credit entries in the `credits` table. Open it with
`framework::core::CreditTable`. Each entry from `at(index)` carries the pack name, author,
license, URL and attribution. Keep the bundle mapped while using the returned text.

Use `FontTable::find` to select a font and the texture GUID in its row to find the atlas.
Check its dimensions against the row before drawing. For each page of credits, call
`layout_text` and `text_quads`. Check `unknown` for missing glyphs and `dropped` for
insufficient buffer capacity. The game decides how packs are arranged, what opens the screen,
and when to change pages.

See [asset licenses](asset-licenses.md) for credits authoring. An older implementation is
available in [the Neon Rumble source history](https://github.com/n0sfer666/like-nes/blob/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble/src/rumble_credits.cpp).
