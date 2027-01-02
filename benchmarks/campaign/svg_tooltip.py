from matplotlib.backends.backend_svg import XMLWriter
from matplotlib.patheffects import AbstractPathEffect


class SVGTooltip(AbstractPathEffect):
    def __init__(self, text):
        super().__init__()
        self.text = text

    def draw_path(self, renderer, gc, tpath, affine, rgbFace=None):
        writer = getattr(renderer, "writer", None)
        if isinstance(writer, XMLWriter):
            writer.element("title", text=self.text)

        super().draw_path(renderer, gc, tpath, affine, rgbFace)
