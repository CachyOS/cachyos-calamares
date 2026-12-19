#   SPDX-FileCopyrightText: no
#   SPDX-License-Identifier: CC0-1.0
#
# Calamares Boilerplate
import libcalamares
libcalamares.globalstorage = libcalamares.GlobalStorage(None)
libcalamares.globalstorage.insert("testing", True)

# Module prep-work
from src.modules.displaymanager import main
default_desktop_environment = main.DesktopEnvironment("startplasma-x11", "kde-plasma.desktop")

import os
from pathlib import Path
from tempfile import TemporaryDirectory
os.makedirs("/tmp/etc/greetd/", exist_ok=True)
try:
    os.remove("/tmp/etc/greetd/config.toml")
except FileNotFoundError as e:
    pass

try:
    import toml
except ImportError:
    # This is a failure of the test-environment.
    import sys
    print("Can't find module toml.", file=sys.stderr)
    sys.exit(0)

# Specific DM test
d = main.DMgreetd("/tmp")
d.set_autologin("d", True, default_desktop_environment)
# .. and again (this time checks load/save)
d.set_autologin("d", True, default_desktop_environment)
d.set_autologin("d", True, default_desktop_environment)


# Noctalia supplies the greeter, while the initial session follows the user's choice.
with TemporaryDirectory() as root:
    target = Path(root)
    config = target / "etc/greetd/config.toml"
    preset = target / "usr/share/noctalia-greeter/config.toml"
    session = target / "usr/share/wayland-sessions/umbriel.desktop"
    for path in (config, preset, session, target / "usr/bin/start-umbriel"):
        path.parent.mkdir(parents=True, exist_ok=True)
    (target / "usr/bin/start-umbriel").touch()
    (target / "usr/bin/noctalia-greeter-session").touch()
    session.write_text("[Desktop Entry]\nName=Umbriel\nExec=start-umbriel\n")
    preset.write_text('[terminal]\nvt = 1\n[default_session]\ncommand = "/usr/bin/noctalia-greeter-session"\n')

    dm = main.DMgreetd(root)
    desktop = main.find_desktop_environment(root)
    dm.set_autologin("demo", True, desktop)
    expected = toml.load(str(preset))
    expected["initial_session"] = {"user": "demo", "command": "/usr/bin/start-umbriel"}
    assert toml.load(str(config)) == expected

    dm.set_autologin("demo", False, desktop)
    assert toml.load(str(config)) == toml.load(str(preset))
