"""Compile C sources as gnu17 on the Arduino 4.0 / GCC 15 toolchain (S31 env).

GCC 15 defaults to C23, where `bool`, `true` and `false` are keywords; libraries
such as QRCode 0.0.1 still typedef them and stop compiling. The framework adds
its own -std=gnu23 to every builder, so each C object is rebuilt with gnu17.
"""

Import("env")


def _strip_std(flags):
    return [f for f in flags if not str(f).startswith("-std=")]


def gnu17_object(env, node):
    if not str(node).endswith(".c"):
        return node
    return env.Object(
        node,
        CFLAGS=_strip_std(env.get("CFLAGS", [])) + ["-std=gnu17"],
        CCFLAGS=_strip_std(env.get("CCFLAGS", [])),
    )


env.AddBuildMiddleware(gnu17_object, "*.c")
