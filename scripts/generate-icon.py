"""Generates the understated Stream Downloader icon (PNG + multi-resolution ICO).

Usage: python scripts/generate-icon.py
Dependency: Pillow (pip install pillow)
"""

from pathlib import Path

from PIL import Image, ImageDraw

RESOURCES = Path(__file__).resolve().parent.parent / "resources"
SIZE = 1024
BACKGROUND = (69, 83, 94, 255)
BORDER = (52, 64, 73, 255)
ARROW = (244, 246, 247, 255)
TRAY = (244, 246, 247, 255)


def render() -> Image.Image:
    image = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)

    margin = 32
    radius = 150
    draw.rounded_rectangle(
        (margin, margin, SIZE - margin, SIZE - margin),
        radius=radius,
        fill=BACKGROUND,
        outline=BORDER,
        width=14,
    )

    # Download arrow, drawn without gradients or effects.
    stem_left, stem_right = 430, 594
    stem_top, stem_bottom = 230, 548
    draw.rectangle((stem_left, stem_top, stem_right, stem_bottom), fill=ARROW)

    head = [(326, 520), (698, 520), (512, 742)]
    draw.polygon(head, fill=ARROW)

    # Receiving tray.
    tray_left, tray_right = 276, 748
    tray_top, tray_bottom = 748, 838
    line_width = 54
    draw.line((tray_left, tray_top, tray_left, tray_bottom), fill=TRAY, width=line_width)
    draw.line(
        (tray_left, tray_bottom, tray_right, tray_bottom),
        fill=TRAY,
        width=line_width,
        joint="curve",
    )
    draw.line((tray_right, tray_bottom, tray_right, tray_top), fill=TRAY, width=line_width)
    for point in ((tray_left, tray_top), (tray_right, tray_top)):
        draw.ellipse(
            (
                point[0] - line_width // 2,
                point[1] - line_width // 2,
                point[0] + line_width // 2,
                point[1] + line_width // 2,
            ),
            fill=TRAY,
        )

    return image


def main() -> None:
    RESOURCES.mkdir(parents=True, exist_ok=True)
    master = render()
    master.resize((256, 256), Image.LANCZOS).save(RESOURCES / "app.png", format="PNG")
    master.save(
        RESOURCES / "app.ico",
        format="ICO",
        sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
    )
    print(f"Icon generated: {RESOURCES / 'app.ico'}")


if __name__ == "__main__":
    main()
