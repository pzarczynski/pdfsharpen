# pdfsharpen

A high-performance command-line tool to sharpen scanned PDFs using unsharp masking. Designed for improving fuzzy or low-quality scans while preserving document metadata.

## Features

- **Fast processing**: Custom C extension for unsharp masking + libturbojpeg for JPEG encoding
- **Multiprocessing support**: Parallel page processing with `--workers` for faster batch jobs
- **RGB pipeline**: Direct RGB processing without alpha channel expansion for lower memory overhead
- **Flexible presets**: Four built-in sharpening presets (`light`, `balanced`, `strong`, `stronger`)
- **Manual control**: Override preset parameters with `--radius`, `--amount`, and `--threshold`
- **Metadata preservation**: Keeps PDF metadata, bookmarks, and table of contents intact
- **Minimal dependencies**: No NumPy, Pillow, or OpenCV required

## Installation

### Arch Linux (AUR)

```bash
# Install from AUR using your preferred helper
yay -S pdfsharpen-git

# Manual installation
git clone https://aur.archlinux.org/pdfsharpen-git.git
cd pdfsharpen-git
makepkg -si
```

### From Source

```bash
git clone https://github.com/pzarczynski/pdfsharpen.git
cd pdfsharpen
pip install .
```

### Dependencies

**Runtime:**
- Python ≥3.9
- `python-pymupdf` (PDF rendering)
- `libjpeg-turbo` (system library for JPEG encoding)

**Build-time:**
- C compiler (gcc/clang)
- Python development headers

## Usage

```bash
# Sharpen with default settings (balanced preset, 300 DPI)
pdfsharpen scan.pdf

# Specify output path and use strong preset
pdfsharpen scan.pdf output.pdf --preset strong

# High-quality output with custom DPI
pdfsharpen scan.pdf --dpi 600 --quality 95

# Parallel processing with 8 workers
pdfsharpen scan.pdf --workers 8

# Manual parameter tuning
pdfsharpen scan.pdf --radius 6 --amount 150 --threshold 10
```

Run `pdfsharpen --help` for detailed information.

## How It Works

1. **Render**: Each PDF page is rasterized to RGB bitmap at specified DPI using PyMuPDF
2. **Sharpen**: Custom C extension applies unsharp mask (brightness extraction → Gaussian blur → contrast enhancement)
3. **Encode**: Pages are JPEG-compressed using libturbojpeg
4. **Assemble**: Compressed images are embedded into new PDF with preserved metadata

The unsharp mask algorithm:
- Extracts brightness (max of RGB channels)
- Applies Gaussian blur with configurable radius
- Enhances contrast where difference exceeds threshold
- Scales RGB channels proportionally to maintain color

## Important Caveats

- **Text is not preserved**: Pages are fully rasterized. Searchable text, selectable content, and hyperlinks are lost.
- **Vector graphics**: All content becomes raster images; ideal for scanned documents, not for vector PDFs.
- **File size**: Output size depends on DPI and JPEG quality. Higher values = larger files.
- **Memory usage**: Processing high-DPI pages in parallel requires significant RAM.

## License

MIT License - see [LICENSE](LICENSE) for details.
