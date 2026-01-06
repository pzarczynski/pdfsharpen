import argparse
import concurrent.futures as cf
import os
import sys

import pymupdf

from pdfsharpen.turbojpeg import encode_jpeg
from pdfsharpen.unsharp import unsharp_rgba

PRESETS = {
    "light": {"radius": 5, "amount": 50, "threshold": 5},
    "balanced": {"radius": 5, "amount": 100, "threshold": 5},
    "strong": {"radius": 7, "amount": 200, "threshold": 7},
    "stronger": {"radius": 7, "amount": 300, "threshold": 10},
}

_WORKER_DOC = None


def _progress_bar(i, total, length=30):
    frac = i / total
    filled = int(length * frac)
    bar = "#" * filled + "-" * (length - filled)
    percent = int(frac * 100)
    sys.stderr.write(f"\r[{bar}] {i}/{total} ({percent:3d}%)")
    if i == total:
        sys.stderr.write("\n")
    sys.stderr.flush()


def _init_worker(src_path):
    # re-open the source pdf to avoid pickling issues
    global _WORKER_DOC
    _WORKER_DOC = pymupdf.open(src_path)


def _process_page(task):
    idx, src_path, dpi, quality, radius, amount, threshold = task

    if _WORKER_DOC is None:
        _init_worker(src_path)

    page = _WORKER_DOC.load_page(idx)
    pix = page.get_pixmap(dpi=dpi, alpha=False)

    buf = bytearray(pix.samples)
    unsharp_rgba(buf, width=pix.w, height=pix.h, channels=3,
                 amount=amount, threshold=threshold, radius=radius)

    jpeg = encode_jpeg(buf, width=pix.w, height=pix.h, channels=3, quality=quality)

    rect = page.rect
    return idx, rect.width, rect.height, jpeg


def process_pages(src_path, page_count, dst, args):
    workers = args.workers or os.cpu_count() or 1

    if workers <= 1:
        doc = pymupdf.open(src_path)
        for i in range(page_count):
            page = doc.load_page(i)
            pix = page.get_pixmap(dpi=args.dpi, alpha=False)
            buf = bytearray(pix.samples)

            unsharp_rgba(buf, width=pix.w, height=pix.h, channels=3,
                         amount=args.amount, threshold=args.threshold, radius=args.radius)

            buf_bytes = encode_jpeg(buf, width=pix.w, height=pix.h,
                                    channels=3, quality=args.quality)

            rect = page.rect
            new_page = dst.new_page(width=rect.width, height=rect.height)
            new_page.insert_image(new_page.rect, stream=buf_bytes)

            _progress_bar(i + 1, page_count)
        doc.close()
        return

    tasks = (
        (idx, src_path, args.dpi, args.quality, args.radius, args.amount, args.threshold)
        for idx in range(page_count)
    )

    with cf.ProcessPoolExecutor(workers, initializer=_init_worker, initargs=(src_path,)) as ex:
        for i, (_, rect_w, rect_h, jpeg) in enumerate(ex.map(_process_page, tasks), start=1):
            new_page = dst.new_page(width=rect_w, height=rect_h)
            new_page.insert_image(new_page.rect, stream=jpeg)
            _progress_bar(i, page_count)


def override_preset(args):
    preset = PRESETS[args.preset]
    for k, v in preset.items():
        if getattr(args, k) is None:
            setattr(args, k, v)
    return args


def parse_cli(argv=None):
    parser = argparse.ArgumentParser(
        description="Sharpen scanned PDFs by rasterizing pages and applying an unsharp mask.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("src", metavar="INPUT", type=str,
                        help="input file path")
    parser.add_argument("dst", metavar="OUTPUT", type=str, nargs="?", default=None,
                        help="output path (default: INPUT-sharpened.pdf)")

    preset_group = parser.add_argument_group("sharpening presets")
    preset_group.add_argument("--preset", choices=PRESETS.keys(), default="balanced", metavar="NAME",
                              help="sharpening preset: light, balanced (default), strong, or stronger")

    quality_group = parser.add_argument_group("quality and performance")
    quality_group.add_argument("--dpi", type=int, default=300, metavar="N",
                               help="rasterization resolution in DPI (default: 300)")
    quality_group.add_argument("--quality", type=int, default=90, metavar="N",
                               help="JPEG compression quality 0-100 (default: 90)")
    quality_group.add_argument("--workers", type=int, default=None, metavar="N",
                               help="parallel worker processes (default: CPU count)")

    manual_group = parser.add_argument_group("Override preset values with custom settings")
    manual_group.add_argument("--radius", type=float, metavar="N",
                              help="Gaussian blur radius in pixels")
    manual_group.add_argument("--amount", type=float, metavar="N",
                              help="sharpening strength as percentage")
    manual_group.add_argument("--threshold", type=int, metavar="N",
                              help="minimum brightness difference to sharpen")
    return parser.parse_args(argv)


def main(argv=None):
    args = parse_cli(argv)
    args = override_preset(args)
    args.dst = args.dst or (os.path.splitext(args.src)[0] + "-sharpened.pdf")

    src = pymupdf.open(args.src)
    metadata = src.metadata
    toc = src.get_toc(simple=False)
    page_count = src.page_count
    src.close()

    dst = pymupdf.open()
    if metadata:
        dst.set_metadata(metadata)
    if toc:
        dst.set_toc(toc)

    process_pages(args.src, page_count, dst, args)

    dst.save(args.dst)
    dst.close()


if __name__ == "__main__":
    main()
