"""Unsharp mask C extension wrapper."""

try:
    from .unsharp import unsharp_rgba
except ImportError:
    # Fallback during development when extension might not be built
    from pdfsharpen.unsharp.unsharp import unsharp_rgba

__all__ = ["unsharp_rgba"]
