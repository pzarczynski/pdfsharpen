from setuptools import Extension, setup

ext = Extension(
    "__init__",
    sources=["py_unsharp.c", "unsharp.c"],
    include_dirs=[],
)

setup(
    name="unsharp",
    version="0.1.0",
    ext_modules=[ext],
)
