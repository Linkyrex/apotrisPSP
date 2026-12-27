#!/usr/bin/env python3
"""Draws the XMB art (psp-xmb/ICON0.PNG, PIC1.PNG) in the Neon theme. Needs PIL."""
import os
import random

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
COLOURS = [(0, 255, 255), (40, 90, 255), (255, 140, 0), (255, 245, 0),
           (40, 255, 80), (200, 40, 255), (255, 30, 80)]
LETTERS = [[" ## ", "#  #", "####", "#  #", "#  #"], ["### ", "#  #", "### ", "#   ", "#   "],
           [" ## ", "#  #", "#  #", "#  #", " ## "], ["###", " # ", " # ", " # ", " # "],
           ["### ", "#  #", "### ", "# # ", "#  #"], ["###", " # ", " # ", " # ", "###"],
           [" ###", "#   ", " ## ", "   #", "### "]]
INK = [6, 2, 3, 4, 0, 1, 5]
SHAPES = [[(0, 0), (1, 0), (2, 0), (3, 0)], [(0, 0), (0, 1), (1, 1), (2, 1)],
          [(2, 0), (0, 1), (1, 1), (2, 1)], [(0, 0), (1, 0), (0, 1), (1, 1)],
          [(1, 0), (2, 0), (0, 1), (1, 1)], [(1, 0), (0, 1), (1, 1), (2, 1)],
          [(0, 0), (1, 0), (1, 1), (2, 1)]]


def block(draw, x, y, size, colour, alpha=255):
    body = size - 1
    light = tuple(c + (255 - c) * 45 // 100 for c in colour)
    dark = tuple(c * 70 // 100 for c in colour)
    draw.rectangle([x, y, x + body - 1, y + body - 1], fill=colour + (alpha,))
    draw.line([x + 1, y, x + body - 2, y], fill=light + (alpha,))
    draw.line([x, y + 1, x, y + body - 2], fill=light + (alpha,))
    draw.line([x + 1, y + body - 1, x + body - 2, y + body - 1], fill=dark + (alpha,))
    draw.line([x + body - 1, y + 1, x + body - 1, y + body - 2], fill=dark + (alpha,))


def logo(image, cx, y, cell):
    draw = ImageDraw.Draw(image, "RGBA")
    x = cx - 31 * cell // 2
    for letter, rows in enumerate(LETTERS):
        for row, line in enumerate(rows):
            for col, mark in enumerate(line):
                if mark == "#":
                    block(draw, x + col * cell, y + row * cell, cell, COLOURS[INK[letter]])
        x += (len(rows[0]) + 1) * cell


def words(image, text, cx, y, size):
    font = ImageFont.truetype(os.path.join(ROOT, "psp-font", "Nunito.ttf"), size)
    font.set_variation_by_name("Bold")
    draw = ImageDraw.Draw(image)
    width = draw.textlength(text, font=font)
    draw.text((cx - width / 2, y), text, font=font, fill=(255, 255, 255))
    return int(width)


def icon():
    image = Image.new("RGB", (144, 80), (0, 0, 0))
    logo(image, 72, 14, 4)
    words(image, "PSP EDITION", 72, 44, 14)
    ImageDraw.Draw(image).rectangle([40, 68, 104, 69], fill=(255, 40, 200))
    return image


def background():
    image = Image.new("RGB", (480, 272), (0, 0, 0))
    draw = ImageDraw.Draw(image, "RGBA")
    random.seed(7)
    for i in range(16):
        piece = i % 7
        x, y = random.randrange(0, 440), random.randrange(-10, 250)
        for dx, dy in SHAPES[piece]:
            block(draw, x + dx * 13, y + dy * 13, 13, COLOURS[piece], 60)
    # The XMB puts its own icons top left, so the name sits lower right.
    logo(image, 330, 150, 8)
    width = words(image, "P S P   E D I T I O N", 330, 198, 17)
    draw.rectangle([330 - width // 2, 226, 330 + width // 2, 227], fill=(255, 40, 200))
    return image


if __name__ == "__main__":
    icon().save(os.path.join(ROOT, "psp-xmb", "ICON0.PNG"))
    background().save(os.path.join(ROOT, "psp-xmb", "PIC1.PNG"))
