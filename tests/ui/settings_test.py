import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

FIRST = "expect Mario Kart 8 Deluxe\nexpect Pikmin 4\nexpect Hades\n"
OPEN = FIRST + "key Ctrl+Comma\nwait 800\nexpect General\n"
MARIO_KART = "switch-mario-kart-8-deluxe.toml"


def demo(dirs):
    dirs.use_demo()


def read_only(*files):
    """The demo with these files read-only, so every change to them fails to save."""
    def setup(dirs):
        dirs.use_demo()
        for relative in files:
            os.chmod(os.path.join(dirs.data, relative), 0o444)
    return setup


def both(*checks):
    def check(result, dirs):
        return [problem for c in checks for problem in (c(result, dirs) or [])]
    return check


def settings_has(*lines):
    def check(result, dirs):
        try:
            with open(os.path.join(dirs.data, "settings.toml")) as f:
                text = f.read()
        except OSError:
            return ["settings.toml wasn't written"]
        return [f"settings.toml lacks: {line}" for line in lines if line not in text]
    return check


def settings_lack(key):
    def check(result, dirs):
        with open(os.path.join(dirs.data, "settings.toml")) as f:
            return [f"settings.toml still has {key}"] if f"{key} =" in f.read() else []
    return check


THEMES = ("Moss", "Mythos", "Steam", "Catppuccin", "Gruvbox", "Rose Pine", "Nord", "Ember")
CUSTOMIZE = OPEN + "click Customize\nwait 800\n"


def style_has(*lines):
    def check(result, dirs):
        path = os.path.join(dirs.data, "themes", "styles", "Soft.toml")
        try:
            with open(path) as f:
                text = f.read()
        except OSError:
            return ["themes/styles/Soft.toml wasn't written"]
        return [f"Soft.toml lacks: {line}" for line in lines if line not in text]
    return check


def unknown_settings(dirs):
    dirs.use_demo()
    dirs.write("themes/styles/Soft.toml", "[rail]\nnope_one = 1\nnope_two = 2\nnope_three = 3\n")


PLATFORM_COLORS = ["#dddddd80", "#3c94d0", "#b06ab3", "#8d7be0", "#3a9f84", "#d65a8f", "#7bb43f", "#c9c04a"]
# Search leaves the one setting; its cells show the eight codes.
COLOR_LIST = (CUSTOMIZE + "click Search settings\ntype platform_colors\nwait 800\nexpect-not Text muted\n"
              + "".join(f"expect-fits {color}\n" for color in PLATFORM_COLORS))
LARGE_VALUES = "[layout]\nspacing = 14\nspacing_small = 8\n[font]\nsize = 18\nsmall_size = 15\n[controls]\ninput_height = 44\n"


def platform_colors(dirs, style=""):
    dirs.use_demo()
    colors = ", ".join(f'"{color}"' for color in PLATFORM_COLORS)
    dirs.write("themes/colors/Ember.toml", f"[overview]\nplatform_colors = [{colors}]\n")
    if style:
        dirs.write("themes/styles/Soft.toml", style)


def tooltip_border(dirs):
    dirs.use_demo()
    dirs.write("themes/colors/Ember.toml", '[tooltip]\nborder = "#dddddd80"\n')
    dirs.write("themes/styles/Soft.toml", LARGE_VALUES)


def missing_rom_folder(dirs):
    dirs.use_demo()
    path = os.path.join(dirs.data, "library", "platforms.toml")
    with open(path) as f:
        text = f.read()
    with open(path, "w") as f:
        f.write(text.replace('rom_folders = ["roms/3ds"]', 'rom_folders = ["roms/3ds", "roms/gone"]'))


def platforms_have(line):
    def check(result, dirs):
        with open(os.path.join(dirs.data, "library", "platforms.toml")) as f:
            return [] if line in f.read() else [f"platforms.toml lacks: {line}"]
    return check


def platforms_lack(text):
    def check(result, dirs):
        with open(os.path.join(dirs.data, "library", "platforms.toml")) as f:
            return [f"platforms.toml still has: {text}"] if text in f.read() else []
    return check


def style_lacks_only(gone, kept):
    def check(result, dirs):
        with open(os.path.join(dirs.data, "themes", "styles", "Soft.toml")) as f:
            text = f.read()
        return ([f"Soft.toml still has: {gone}"] if gone in text else []) + [
            f"Soft.toml lacks: {key}" for key in kept if key not in text]
    return check


def set_value(description, old, new):
    return (f"click Search settings\ntype {description}\nwait 800\nclick {old}\nkey Ctrl+A\ntype {new}\nkey Return\n"
            f"wait 500\nexpect {new}\nclick {description}\nkey Ctrl+A\nkey Delete\nwait 500\n")


SCENARIOS = [
    Scenario("Ctrl+Comma opens Settings, every category opens its page, Ctrl+W closes it",
             [(OPEN + "".join(f"click {name}\nwait 500\n" for name in (
                 "Game page", "Library", "Steam", "Heroic", "Mod managers", "Platforms", "Emulators", "Metadata",
                 "Appearance", "Customize", "Keyboard", "General"))
               + "key Ctrl+W\nwait 400\nexpect-not General\n" + FIRST, None)], demo),
    Scenario("General switches change live, persist in settings.toml and show the same after a restart",
             [(OPEN + "expect-off Show toolbar\nexpect-on Show rail\nexpect-off Reduce motion\n"
               + "toggle Show toolbar\ntoggle Show rail\ntoggle Reduce motion\ntoggle Start in fullscreen\n"
               + "toggle Use system locale\nexpect-on Show toolbar\nexpect-off Show rail\nexpect-on Reduce motion\n"
               + "wait 600\n",
               settings_has("toolbar = true", "rail_hidden = true", "reduce_motion = true", "start_fullscreen = true",
                            "system_locale = false")),
              (OPEN + "expect-on Show toolbar\nexpect-off Show rail\nexpect-on Reduce motion\n"
               + "expect-on Start in fullscreen\nexpect-off Use system locale\n"
               + "toggle Show toolbar\ntoggle Show rail\ntoggle Reduce motion\ntoggle Start in fullscreen\n"
               + "toggle Use system locale\nwait 600\n", None),
              (OPEN + "expect-off Show toolbar\nexpect-on Show rail\nexpect-off Reduce motion\n"
               + "expect-off Start in fullscreen\nexpect-on Use system locale\n", None)], demo),
    Scenario("General switches go back when settings.toml can't be written, every time",
             [(OPEN + "expect-off Show toolbar\ntoggle Show toolbar\nexpect-off Show toolbar\n"
               + "expect-has Couldn't save settings.toml\ntoggle Show toolbar\nexpect-off Show toolbar\n"
               + "expect-on Show rail\ntoggle Show rail\nexpect-on Show rail\n",
               settings_lack("toolbar"))], read_only("settings.toml")),
    Scenario("the General list and session length go back when they can't be saved",
             [(OPEN + "click Keep the launcher open\nwait 500\nclick Minimize the launcher\nwait 600\n"
               + "expect Keep the launcher open\nexpect-not Minimize the launcher\n"
               # Saved by the timer while still in the field, then by Return.
               + "click 30\nkey Ctrl+A\ntype 45\nwait 900\nexpect 30\nexpect-not 45\n"
               + "key Ctrl+A\ntype 50\nkey Return\nwait 300\nexpect 30\nexpect-not 50\n",
               both(settings_lack("while_running"), settings_lack("min_session_seconds")))],
             read_only("settings.toml")),
    Scenario("the style list goes back when the switch can't be saved",
             [(OPEN + "click Appearance\nwait 500\nclick Soft\nwait 500\nclick Sharp\nwait 800\n"
               + "expect Soft\nexpect-not Sharp\n", settings_lack("style"))], read_only("settings.toml")),
    Scenario("a failed save can be dismissed from a page's problems popup, and comes back when it fails again",
             [(OPEN + "toggle Show toolbar\nwait 400\nclick 1 problem\nwait 500\nclick Dismiss\nwait 500\n"
               + "expect-not 1 problem\nexpect-not Dismiss\ntoggle Show toolbar\nwait 400\nexpect 1 problem\n",
               None)], read_only("settings.toml")),
    Scenario("the notification center's Problems dialog dismisses a failed save and nothing that a read found",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Ctrl+D\nwait 600\n"
               + "key F6\nwait 600\nclick 2 lines skipped\n"
               + "wait 600\nexpect-has Could not save library/games\nclick Dismiss\nwait 4000\n"
               + "expect-not Dismiss\nexpect-not-has Could not save library/games\nexpect-has Azahar isn't installed\n",
               None)], read_only(f"library/games/{MARIO_KART}")),
    Scenario("every theme card applies its theme with no warnings, and the last one persists",
             [(OPEN + "click Appearance\nwait 500\n"
               + "".join(f"click {name}\nwait 600\nexpect This is the theme {name}\n" for name in THEMES)
               + "click Nord\nwait 600\nexpect This is the theme Nord\n",
               settings_has('colors = "Nord"')),
              (OPEN + "click Appearance\nwait 500\nexpect This is the theme Nord\n", None)], demo),
    Scenario("the style and colors lists switch the pair live, and it persists",
             [(OPEN + "click Appearance\nwait 500\nclick Soft\nwait 500\nclick Sharp\nwait 800\n"
               + "expect This pair isn't a saved theme\nclick Sharp\nwait 500\nclick Round\nwait 800\n",
               settings_has('style = "Round"')),
              (OPEN + "click Appearance\nwait 500\nexpect Round\n", None)], demo),
    Scenario("the radius tiers change live and persist in the style",
             [(CUSTOMIZE + set_value("Big panels", "12", "0") + set_value("Rows, tags, inputs", "6", "30")
               + set_value("Small details: icons", "4", "0")
               + "key Ctrl+W\nwait 400\n" + FIRST,
               style_has("large = 0", "small = 30", "tiny = 0")),
              (CUSTOMIZE + "click Search settings\ntype Big panels\nwait 800\nexpect 0\n", None)], demo),
    Scenario("gradient directions change with no warnings and persist",
             [(CUSTOMIZE + "click Search settings\ntype Default gradient direction\nwait 800\n"
               + "".join(f"click Down\nwait 400\nclick {d}\nwait 500\nexpect {d}\n"
                         for d in ("Up",))
               + "click Up\nwait 400\nclick Right\nwait 500\nclick Right\nwait 400\nclick Left\nwait 500\n"
               + "key Ctrl+W\nwait 400\n" + FIRST,
               style_has('gradient_direction = "left"'))], demo),
    Scenario("a followers link filters the list to the settings that follow it, Clear all brings it back",
             [(CUSTOMIZE + "click Search settings\ntype Default gradient direction\nwait 800\nclick 15 follow\nwait 800\n"
               + "expect Following\nexpect-has Following Layout\nclick Default gradient direction\nkey Ctrl+A\nkey Delete\n"
               + "wait 600\nexpect 15 settings\nexpect Rail\nexpect Launch button\nclick Clear all\nwait 600\n"
               + "expect-not Following\nexpect Palette\n", None)], demo),
    Scenario("the Show menu narrows Customize to colors or style, and back to all",
             [(CUSTOMIZE + "click Show\nwait 500\nclick Colors\nwait 600\nexpect Background\nexpect-not Large\n"
               + "click Style\nwait 600\nexpect Large\nexpect-not Background\n"
               + "click All\nwait 600\nexpect Background\nexpect Large\n", None)], demo),
    Scenario("the Problems popup deletes one unknown theme setting or all of them, and Undo puts them back",
             [(CUSTOMIZE + "click 3 problems\nwait 500\n"
               + "click Delete rail.nope_one from themes/styles/Soft.toml\nwait 600\n"
               + "expect Deleted rail.nope_one\nexpect 2 problems\n"
               + "expect Delete 2 unknown settings?\nclick Delete\nwait 600\nexpect Deleted 2 unknown settings\n"
               + "expect-not 2 problems\nclick Undo\nwait 600\nexpect 2 problems\n",
               style_lacks_only("nope_one", ("nope_two", "nope_three")))], unknown_settings),
    Scenario("the notification center's Problems dialog shows each problem's file and line, and deletes every unknown theme "
             "setting at once",
             [(FIRST + "key F6\nwait 600\nclick 5 lines skipped\nwait 600\n"
               + "expect unknown setting rail.nope_one\nexpect themes/styles/Soft.toml · line 2\n"
               + "expect Delete 3 unknown settings?\nclick Delete\nwait 800\nexpect Deleted 3 unknown settings\n"
               + "expect-not unknown setting rail.nope_one\n",
               style_lacks_only("nope_", ()))], unknown_settings),
    Scenario("the Platforms page's problems popup takes a missing ROM folder off its platform, and it stays off",
             [(OPEN + "click Platforms\nwait 800\nclick 3 problems\nwait 500\nclick Remove roms/gone from 3DS\nwait 800\n"
               + "expect Removed a ROM folder from 3DS\nexpect 2 problems\n", platforms_lack("roms/gone")),
              (OPEN + "click Platforms\nwait 800\nexpect 2 problems\n", None)], missing_rom_folder),
    Scenario("the notification center's Problems dialog takes a missing ROM folder off its platform, and Undo puts it back",
             [(FIRST + "key F6\nwait 600\nclick 3 lines skipped\nwait 600\nclick Remove roms/gone from 3DS\nwait 800\n"
               + "expect Removed a ROM folder from 3DS\nclick Undo\nwait 1500\nexpect-has ROM folder roms/gone\n",
               platforms_have('rom_folders = ["roms/3ds", "roms/gone"]'))], missing_rom_folder),
    Scenario("the Library page's problems popup takes a missing ROM folder off its platform, and Undo puts it back",
             [(OPEN + "click-first Library\nwait 800\nclick 3 problems\nwait 500\nclick Remove roms/gone from 3DS\nwait 800\n"
               + "expect Removed a ROM folder from 3DS\nclick Undo\nwait 1500\nexpect 3 problems\n",
               platforms_have('rom_folders = ["roms/3ds", "roms/gone"]'))], missing_rom_folder),
    Scenario("the App icon picker lists every color theme, Escape leaves it unchanged, a pick persists, and Match theme "
             "removes it",
             [(OPEN + "expect The icon in your applications menu and on the window.\n"
               + "click Match theme\nwait 500\n" + "".join(f"expect {name}\n" for name in THEMES)
               + "key Escape\nwait 500\nexpect-not Catppuccin\nexpect General\n"
               + "click Match theme\nwait 500\nclick Moss\nwait 600\nexpect-not Catppuccin\nexpect Moss\n",
               settings_has('app_icon = "Moss"')),
              (OPEN + "expect Moss\nexpect-not Match theme\nclick Moss\nwait 500\nclick Match theme\nwait 600\n"
               + "expect-not Catppuccin\nexpect Match theme\n", settings_lack("app_icon"))], demo),
    Scenario("a color list's cells show their whole code",
             [(COLOR_LIST, None)], platform_colors),
    Scenario("a color list's cells show their whole code with large theme values",
             [(COLOR_LIST, None)], lambda dirs: platform_colors(dirs, LARGE_VALUES)),
    Scenario("a color setting's field shows its whole code with large theme values",
             [(CUSTOMIZE + "click Search settings\ntype tooltip\nwait 800\nexpect-fits #dddddd80\n", None)],
             tooltip_border),
    Scenario("the minimum session length persists",
             [(OPEN + "click 30\nkey Ctrl+A\ntype 45\nkey Return\nwait 800\n",
               settings_has("min_session_seconds = 45")),
              (OPEN + "expect 45\n", None)], demo),
]

sys.exit(run_scenarios(SCENARIOS))
