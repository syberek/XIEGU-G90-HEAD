Import("env")

import os

# PlatformIO's Windows native platform expects gcc/g++ on PATH. The tool is
# installed by: pio pkg install -g -t toolchain-gccmingw32
tool_bin = os.path.join(
    env.subst("$PROJECT_CORE_DIR"), "packages", "toolchain-gccmingw32", "bin"
)
if os.path.isdir(tool_bin):
    env.PrependENVPath("PATH", tool_bin)

env.Append(LINKFLAGS=["-static", "-static-libgcc", "-static-libstdc++"])
