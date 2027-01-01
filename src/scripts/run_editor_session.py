# Launches and closes editors through a machine-wide registry so several agents can share one machine.
# Every editor gets an index and one primary owner, the only one allowed to close it.
# A secondary owner borrows the editor with the permissions that the primary owner grants.
# Permissions are independent, none includes another: export-uasset, audit-uasset, edit-uasset, migrate-uasset, run-read-only-script, run-script.
# <permissions> is a comma-separated list of them.
# Usage:
#   python run_editor_session.py launch --owner <name> [--secondary <name>=<permissions>]... [--uproject <path>] [--visible] [--nosound] [-- <extra editor args>]
#   python run_editor_session.py request --as <name> <index> <permissions>
#   python run_editor_session.py grant --owner <name> <index> <secondary> [<permissions>]
#   python run_editor_session.py revoke --owner <name> <index> <secondary> [<permissions>]
#   python run_editor_session.py check [--uproject <path>] <permission|RunName>
#   python run_editor_session.py request-close --as <name> <index>
#   python run_editor_session.py close --owner <name> <index>
#   python run_editor_session.py release --owner <name> [--uproject <path>]
#   python run_editor_session.py release --any
#   python run_editor_session.py list
#   python run_editor_session.py running [--uproject <path>]

import ctypes
import getpass
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

REGISTRY_DIR = Path(os.environ.get("LOCALAPPDATA", str(Path.home()))) / "UAssetWorkbench"
REGISTRY_PATH = REGISTRY_DIR / "editor_sessions.json"
LOCK_PATH = REGISTRY_DIR / "editor_sessions.lock"
LOCK_TIMEOUT_SEC = 10.0

# Auto add bypasses the ignore list. A map saved to /Temp/ adds the whole Saved folder to revision control.
# The provider stays on. Asset saves still add new files under Content.
NO_AUTO_ADD_ARG = "-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bSCCAutoAddNewFiles=False"

# No window is created at all, so the editor never takes focus from whatever the user is in. -unattended keeps a
# modal dialog from hanging unseen.
OFFSCREEN_ARGS = ["-RenderOffScreen", "-unattended", "-nosplash", NO_AUTO_ADD_ARG]

# Sound stays on unless the caller asks. An offscreen editor still plays sound through the speakers.
NOSOUND_ARGS = ["-nosound"]

EXIT_OK = 0
EXIT_NONE = 1
EXIT_USAGE = 2
EXIT_REFUSED = 3

# Close, build, map change and PIE stay with the primary owner and have no permission.
PERMISSIONS = ("export-uasset", "audit-uasset", "edit-uasset", "migrate-uasset", "run-read-only-script", "run-script")
ANYONE = "*"

USAGE = "usage: run_editor_session.py launch --owner <name> [--secondary <name>=<permissions>] | request --as <name> <index> <permissions> | grant --owner <name> <index> <secondary> [<permissions>] | revoke --owner <name> <index> <secondary> [<permissions>] | check <permission|RunName> | request-close --as <name> <index> | close --owner <name> <index> | release --owner <name> | release --any | list\npermissions, comma-separated: " + ", ".join(PERMISSIONS)


def default_uproject():
    project_dir = Path(__file__).resolve().parents[3]
    found = sorted(project_dir.glob("*.uproject"))
    return found[0] if found else None


# Git Bash rewrites an argument such as /Game/Maps/X into <Git root>/Game/Maps/X before python starts.
# EXEPATH is the bin folder of that Git. An argument under its root that is no real path gets its own value back.
def restore_rewritten_argument(argument):
    exe_path = os.environ.get("EXEPATH", "")
    if not exe_path:
        return argument
    root = str(Path(exe_path).parent).replace("\\", "/").rstrip("/") + "/"
    key, separator, value = argument.partition("=") if argument.startswith("-") else ("", "", argument)
    normalized = value.replace("\\", "/")
    if normalized.lower().startswith(root.lower()) and not os.path.exists(value):
        return key + separator + normalized[len(root) - 1:]
    return argument


def normalize_dir(path):
    return os.path.normcase(os.path.normpath(str(path)))


class RegistryLock:
    def __enter__(self):
        REGISTRY_DIR.mkdir(parents=True, exist_ok=True)
        deadline = time.time() + LOCK_TIMEOUT_SEC
        while True:
            try:
                self.fd = os.open(str(LOCK_PATH), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
                return self
            except FileExistsError:
                # A lock older than the timeout was left by a crashed run.
                stale = time.time() - LOCK_PATH.stat().st_mtime > LOCK_TIMEOUT_SEC
                if stale or time.time() > deadline:
                    LOCK_PATH.unlink(missing_ok=True)
                    continue
                time.sleep(0.1)

    def __exit__(self, *args):
        os.close(self.fd)
        LOCK_PATH.unlink(missing_ok=True)


# A killed process with a stuck driver call stays in the process list until a reboot. Its exit code is already set.
def has_exited(pid):
    PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
    STILL_ACTIVE = 259
    kernel32 = ctypes.WinDLL("kernel32")
    kernel32.OpenProcess.restype = ctypes.c_void_p
    handle = kernel32.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not handle:
        return False
    code = ctypes.c_ulong(STILL_ACTIVE)
    kernel32.GetExitCodeProcess(ctypes.c_void_p(handle), ctypes.byref(code))
    kernel32.CloseHandle(ctypes.c_void_p(handle))
    return code.value != STILL_ACTIVE


def is_editor_alive(pid):
    out = subprocess.run(["tasklist", "/FI", "PID eq {}".format(pid), "/FO", "CSV", "/NH"], capture_output=True, text=True).stdout
    return "UnrealEditor" in out and not has_exited(pid)


def load_live_sessions():
    try:
        sessions = json.loads(REGISTRY_PATH.read_text(encoding="utf-8"))
    except (FileNotFoundError, ValueError):
        sessions = []
    return [s for s in sessions if is_editor_alive(s["pid"])]


def save_sessions(sessions):
    REGISTRY_PATH.write_text(json.dumps(sessions, indent=2), encoding="utf-8")


def engine_editor_exe(uproject):
    association = json.loads(Path(uproject).read_text(encoding="utf-8"))["EngineAssociation"]
    import winreg
    key = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\EpicGames\Unreal Engine\{}".format(association))
    engine_dir = winreg.QueryValueEx(key, "InstalledDirectory")[0]
    return Path(engine_dir) / "Engine" / "Binaries" / "Win64" / "UnrealEditor.exe"


def describe_secondary(entry):
    asked = " asks {}".format(",".join(entry["requested"])) if entry["requested"] else ""
    return "{}:{}{}".format(entry["name"], ",".join(entry["granted"]) or "none", asked)


def describe(session):
    secondary = "; ".join(describe_secondary(e) for e in session.get("secondary", [])) or "none"
    waiting = " waiting-for-close=[{}]".format(", ".join(session["waiting"])) if session.get("waiting") else ""
    return "EDITOR #{} pid={} primary={} secondary=[{}]{} project={} sound={}".format(session["index"], session["pid"], session["owner"], secondary, waiting, session["uproject"], session.get("sound", "on"))


# Empty when a person runs the script.
def caller_session():
    return os.environ.get("CLAUDE_CODE_SESSION_ID", "")


# An editor that a person launches has the Windows user name as its owner. A missing session id proves nothing, agents clear their
# session variables before they open an editor for the user.
def is_opened_by_person(session):
    return not session.get("owner_session") and session["owner"].lower() == getpass.getuser().lower()


def make_secondary(name, granted=()):
    return {"name": name, "granted": list(granted), "requested": [], "session": ""}


# None when the text names an unknown permission or no permission.
def parse_permissions(text):
    names = {p.strip() for p in text.split(",") if p.strip()}
    if not names or names - set(PERMISSIONS):
        return None
    return [p for p in PERMISSIONS if p in names]


def merge_permissions(current, added):
    return [p for p in PERMISSIONS if p in current or p in added]


def find_secondary(session, name):
    return next((e for e in session.get("secondary", []) if e["name"] == name), None)


def is_permitted(session, permission):
    caller = caller_session()
    granted = [e for e in session.get("secondary", []) if e["granted"]]
    # An editor that a person opened without naming a secondary owner is open to every agent.
    is_open = is_opened_by_person(session) and not granted
    if not caller or is_open or caller == session.get("owner_session"):
        return True
    mine = [e for e in granted if e["name"] == ANYONE or e["session"] == caller]
    return any(permission in e["granted"] for e in mine)


# Same groups as run_commandlet.sh. Migrate is separate because RenameAsset saves every unsaved package in the editor.
def run_permission(run):
    if run.endswith("Export"):
        return "export-uasset"
    if run.startswith("Audit"):
        return "audit-uasset"
    if run.startswith(("Edit", "Create")) or run.endswith("Import"):
        return "edit-uasset"
    return "migrate-uasset"


# Editors of one project share a task queue and any of them can take the task. The caller needs all of them.
def find_refusals(project_dir, permission, index=None):
    with RegistryLock():
        sessions = load_live_sessions()
    on_project = [s for s in sessions if normalize_dir(Path(s["uproject"]).parent) == normalize_dir(project_dir)]
    targets = [s for s in on_project if index is None or s["index"] == index]
    return [s for s in targets if not is_permitted(s, permission)]


def print_refusals(refusals, permission):
    for session in refusals:
        print("REFUSED: {} needs '{}' from its primary owner".format(describe(session), permission))
        print('  Run: python run_editor_session.py request --as "<your agent name>" {} {}'.format(session["index"], permission))
        if not is_opened_by_person(session):
            print('  If you are the primary owner, that request with --as "{}" gives the editor back to this session.'.format(session["owner"]))


def cmd_check(uproject, target):
    permission = target if target in PERMISSIONS else run_permission(target)
    refusals = find_refusals(Path(uproject).resolve().parent, permission)
    print_refusals(refusals, permission)
    return EXIT_REFUSED if refusals else EXIT_OK


def cmd_request(name, index, permissions):
    with RegistryLock():
        sessions = load_live_sessions()
        session = next((s for s in sessions if s["index"] == index), None)
        if session is None:
            print("REFUSED: no live editor #{} in the registry".format(index))
            return EXIT_REFUSED

        # The recorded session is missing or outdated when the primary owner asks for its own editor.
        if name == session["owner"] and not is_opened_by_person(session):
            session["owner_session"] = caller_session()
            save_sessions(sessions)
            print("PRIMARY {}".format(describe(session)))
            return EXIT_OK

        entry = find_secondary(session, name)
        if entry is not None:
            entry["session"] = caller_session()
        missing = [p for p in permissions if not is_permitted(session, p)]
        if not missing:
            save_sessions(sessions)
            print("GRANTED {}".format(describe(session)))
            return EXIT_OK

        if entry is None:
            entry = make_secondary(name)
            entry["session"] = caller_session()
            session.setdefault("secondary", []).append(entry)
        entry["requested"] = missing
        save_sessions(sessions)

    print("REQUESTED {}".format(describe(session)))
    if is_opened_by_person(session):
        print("  A person opened this editor. Ask the user.")
        return EXIT_NONE
    print("  Send this to '{}' directly, not through the user. Add the assets and the expected duration.".format(session["owner"]))
    print("  ----")
    print("  {} asks for '{}' on your EDITOR #{}.".format(name, ",".join(missing), index))
    print('  Approve: python Plugins/UAssetWorkbench/scripts/run_editor_session.py grant --owner "{}" {} "{}"'.format(session["owner"], index, name))
    print("  Append a comma-separated list to approve only a part. Then reply to {}, with the reason if you decline.".format(name))
    return EXIT_NONE


def find_owned(sessions, owner, index):
    session = next((s for s in sessions if s["index"] == index), None)
    if session is None:
        print("REFUSED: no live editor #{} in the registry".format(index))
    elif session["owner"] != owner:
        print("REFUSED: '{}' is not the primary owner of {}".format(owner, describe(session)))
        session = None
    return session


def cmd_grant(owner, index, name, permissions):
    with RegistryLock():
        sessions = load_live_sessions()
        session = find_owned(sessions, owner, index)
        if session is None:
            return EXIT_REFUSED
        entry = find_secondary(session, name)
        permissions = permissions or (entry["requested"] if entry else None)
        if not permissions:
            print("REFUSED: '{}' has no open request on editor #{}, name the permissions".format(name, index))
            return EXIT_REFUSED
        if entry is None:
            entry = make_secondary(name)
            session.setdefault("secondary", []).append(entry)
        entry["granted"], entry["requested"] = merge_permissions(entry["granted"], permissions), []
        save_sessions(sessions)
    print("GRANTED {}".format(describe(session)))
    return EXIT_OK


# Without permissions the secondary owner loses all of them.
def cmd_revoke(owner, index, name, permissions):
    with RegistryLock():
        sessions = load_live_sessions()
        session = find_owned(sessions, owner, index)
        if session is None:
            return EXIT_REFUSED
        entry = find_secondary(session, name)
        if entry is not None:
            entry["granted"] = [p for p in entry["granted"] if permissions and p not in permissions]
            if not entry["granted"]:
                session["secondary"].remove(entry)
        save_sessions(sessions)
    print("REVOKED {}".format(describe(session)))
    return EXIT_OK


# Several agents can wait for one editor. The registry keeps their order.
def cmd_request_close(name, index):
    with RegistryLock():
        sessions = load_live_sessions()
        session = next((s for s in sessions if s["index"] == index), None)
        if session is None:
            print("NOTHING TO CLOSE: no live editor #{} in the registry".format(index))
            return EXIT_OK
        if name == session["owner"]:
            print("REFUSED: '{}' is the primary owner, use close".format(name))
            return EXIT_REFUSED
        waiting = session.setdefault("waiting", [])
        if name not in waiting:
            waiting.append(name)
        save_sessions(sessions)

    print("WAITING {}".format(describe(session)))
    if is_opened_by_person(session):
        print("  A person opened this editor. Ask the user.")
        return EXIT_NONE
    print("  Send this to '{}' directly, not through the user. Add the reason, for example a build.".format(session["owner"]))
    print("  ----")
    print("  {} needs your EDITOR #{} closed. Save your work first.".format(name, index))
    print('  Close: python Plugins/UAssetWorkbench/scripts/run_editor_session.py close --owner "{}" {}'.format(session["owner"], index))
    print("  Then tell {}. If you still need the editor, reply with the time you expect to finish.".format(name))
    return EXIT_NONE


def print_close_request(session, name):
    print('  Run: python run_editor_session.py request-close --as "{}" {}'.format(name, session["index"]))


def print_closed(session):
    print("CLOSED {}".format(describe(session)))
    borrowers = [e["name"] for e in session.get("secondary", []) if e["granted"] and e["name"] != ANYONE]
    if borrowers:
        print("NOTE: tell the secondary owners that the editor is gone: {}".format(", ".join(borrowers)))
    waiting = session.get("waiting", [])
    if waiting:
        print("NOTE: tell '{}' that it goes next. Do not launch again before it is done.".format(waiting[0]))
    if len(waiting) > 1:
        print("  '{}' then hands over in this order: {}".format(waiting[0], ", ".join(waiting[1:])))


# A Claude started from this editor or its children would take inherited session variables for its own.
# Variables registered for the user or the machine stay.
def editor_environment():
    import winreg
    registered = set()
    for root, key_path in ((winreg.HKEY_CURRENT_USER, "Environment"), (winreg.HKEY_LOCAL_MACHINE, r"SYSTEM\CurrentControlSet\Control\Session Manager\Environment")):
        with winreg.OpenKey(root, key_path) as key:
            registered |= {winreg.EnumValue(key, i)[0].upper() for i in range(winreg.QueryInfoKey(key)[1])}
    return {k: v for k, v in os.environ.items() if not k.upper().startswith("CLAUDE") or k.upper() in registered}


def cmd_launch(owner, secondary, uproject, visible, nosound, extra_args):
    uproject = Path(uproject).resolve()
    window_args = ([] if visible else OFFSCREEN_ARGS) + (NOSOUND_ARGS if nosound else [])
    project_dir = uproject.parent
    with RegistryLock():
        sessions = load_live_sessions()
        used = {s["index"] for s in sessions}
        index = next(i for i in range(1, len(used) + 2) if i not in used)

        # A heartbeat left by a killed editor makes the task queue look online. Only clear it when
        # no live editor of this project owns it.
        same_project = [s for s in sessions if normalize_dir(Path(s["uproject"]).parent) == normalize_dir(project_dir)]
        person_editors = [p for p in unregistered_processes(sessions, project_dir) if p["kind"] == "editor"]
        if not same_project and not person_editors:
            (project_dir / "Saved" / "UAssetWorkbenchTaskQueue" / ".alive").unlink(missing_ok=True)

        flags = subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
        proc = subprocess.Popen([str(engine_editor_exe(uproject)), str(uproject)] + window_args + extra_args, env=editor_environment(), creationflags=flags, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        session = {"index": index, "pid": proc.pid, "owner": owner, "owner_session": caller_session(), "secondary": secondary, "uproject": str(uproject), "sound": "off" if nosound else "on", "started": time.strftime("%Y-%m-%d %H:%M:%S")}
        sessions.append(session)
        save_sessions(sessions)

    print(describe(session))
    if not session["owner_session"] and not is_opened_by_person(session):
        print("NOTE: CLAUDE_CODE_SESSION_ID is not set, so this editor refuses its primary owner too. Keep the CLAUDE variables, launch removes them from the editor.")
        print('  Run in a shell that has it: python run_editor_session.py request --as "{}" {} export-uasset'.format(owner, index))
    for other in [describe(s) for s in same_project] + [describe_unregistered(p) for p in person_editors]:
        print("NOTE: {} also runs this project, pass --editor {} to execute_python_in_editor.py".format(other, index))
    return EXIT_OK


# taskkill /F skips the editor's shutdown, which is what deletes the heartbeat file. Left behind, its pid can be
# handed to an unrelated process and read as a live editor.
def clear_heartbeat(session):
    alive = Path(session["uproject"]).parent / "Saved" / "UAssetWorkbenchTaskQueue" / ".alive"
    try:
        if alive.read_text(encoding="utf-8").strip() == str(session["pid"]):
            alive.unlink()
    except OSError:
        pass


def cmd_close(owner, index):
    with RegistryLock():
        sessions = load_live_sessions()
        session = next((s for s in sessions if s["index"] == index), None)
        if session is None:
            print("REFUSED: no live editor #{} in the registry".format(index))
            save_sessions(sessions)
            return EXIT_REFUSED
        if session["owner"] != owner:
            print("REFUSED: only the primary owner '{}' closes {}".format(session["owner"], describe(session)))
            print_close_request(session, owner)
            return EXIT_REFUSED

        # /T takes the editor's own children (shader workers, live coding console) down with it.
        subprocess.run(["taskkill", "/F", "/T", "/PID", str(session["pid"])], capture_output=True)
        clear_heartbeat(session)
        sessions.remove(session)
        save_sessions(sessions)

    print_closed(session)
    return EXIT_OK


def cmd_release(owner, uproject):
    project_dir = normalize_dir(Path(uproject).resolve().parent)
    with RegistryLock():
        sessions = load_live_sessions()
        on_project = [s for s in sessions if normalize_dir(Path(s["uproject"]).parent) == project_dir]
        mine = [s for s in on_project if s["owner"] == owner]
        for session in mine:
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(session["pid"])], capture_output=True)
            clear_heartbeat(session)
            sessions.remove(session)
            print_closed(session)
        save_sessions(sessions)

    # A build links into Binaries of this project, any other editor still holding it fails the build.
    others = [s for s in on_project if s["owner"] != owner]
    for session in others:
        print("BLOCKED by {}".format(describe(session)))
        print_close_request(session, owner)
    unregistered = unregistered_processes(sessions, project_dir)
    for process in unregistered:
        print("BLOCKED by {}".format(describe_unregistered(process)))
        print("  Wait until it ends." if process["kind"] == "commandlet" else "  Only the person who opened it closes it.")
    return EXIT_REFUSED if others or unregistered else EXIT_OK


# Every editor process on the machine, registered or not, with the .uproject its command line names.
# UnrealEditor-Cmd counts. A hung commandlet or test run is a zombie without a window.
def all_editor_processes():
    query = "Get-CimInstance Win32_Process -Filter \"Name = 'UnrealEditor.exe' or Name = 'UnrealEditor-Cmd.exe'\" | ForEach-Object { [string]$_.ProcessId + [char]9 + $_.Name + [char]9 + $_.CommandLine }"
    out = subprocess.run(["powershell.exe", "-NoProfile", "-Command", query], capture_output=True, text=True).stdout
    editors = []
    for line in out.splitlines():
        pid, _, rest = line.partition("\t")
        name, _, command_line = rest.partition("\t")
        if pid.strip().isdigit() and not has_exited(int(pid)):
            # No colon after the drive letter, so an unquoted editor path before the project does not match.
            uproject = re.search(r'([A-Za-z]:[^":]*?\.uproject)', command_line)
            is_game = re.search(r"\s-game(\s|$)", command_line, re.IGNORECASE)
            kind = "commandlet" if "-cmd" in name.lower() else "game" if is_game else "editor"
            editors.append({"pid": int(pid), "uproject": uproject.group(1) if uproject else "", "kind": kind})
    return editors


# Nobody registered these. An editor started directly counts as opened by a person.
def unregistered_processes(sessions, project_dir=None):
    registered = {s["pid"] for s in sessions}
    found = [p for p in all_editor_processes() if p["pid"] not in registered]
    if project_dir is None:
        return found
    return [p for p in found if p["uproject"] and normalize_dir(Path(p["uproject"]).parent) == normalize_dir(project_dir)]


def describe_unregistered(process):
    opened = "" if process["kind"] == "commandlet" else " opened by a person"
    return "UNREGISTERED {} pid={}{} project={}".format(process["kind"], process["pid"], opened, process["uproject"] or "unknown")


# Clears zombie editors. Every editor closes, whatever its owner, its project or its registration.
def cmd_release_any():
    with RegistryLock():
        sessions = load_live_sessions()
        for session in sessions:
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(session["pid"])], capture_output=True)
            clear_heartbeat(session)
            print("CLOSED {}".format(describe(session)))
        save_sessions([])
        for process in unregistered_processes(sessions):
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(process["pid"])], capture_output=True)
            if process["uproject"]:
                clear_heartbeat(process)
            print("CLOSED {}".format(describe_unregistered(process)))
    return EXIT_OK


def cmd_list():
    with RegistryLock():
        sessions = load_live_sessions()
        save_sessions(sessions)
    for session in sessions:
        print(describe(session))
    unregistered = unregistered_processes(sessions)
    for process in unregistered:
        print(describe_unregistered(process))
    if not sessions and not unregistered:
        print("no editor is running")
    return EXIT_OK


# run_commandlet.sh asks this while the heartbeat is missing. An editor that is still starting has
# no heartbeat yet, and a standalone commandlet would then write the assets that editor is loading.
def cmd_running(uproject):
    project_dir = normalize_dir(Path(uproject).resolve().parent)
    with RegistryLock():
        sessions = load_live_sessions()
    on_project = [s for s in sessions if normalize_dir(Path(s["uproject"]).parent) == project_dir]
    # A game process and a commandlet never write a heartbeat.
    lines = [describe(s) for s in on_project] + [describe_unregistered(p) for p in unregistered_processes(sessions, project_dir) if p["kind"] == "editor"]
    for line in lines:
        print(line)
    return EXIT_OK if lines else EXIT_NONE


def find_session(index):
    with RegistryLock():
        return next((s for s in load_live_sessions() if s["index"] == index), None)


def main(argv):
    if not argv:
        print(USAGE)
        return EXIT_USAGE

    command, rest = argv[0], argv[1:]
    extra_args = []
    if "--" in rest:
        split = rest.index("--")
        rest, extra_args = rest[:split], rest[split + 1:]
        extra_args = [restore_rewritten_argument(argument) for argument in extra_args]

    def take(flag):
        if flag in rest:
            i = rest.index(flag)
            value = rest[i + 1]
            del rest[i:i + 2]
            return value
        return None

    owner = take("--owner")
    requester = take("--as")
    secondary = []
    while "--secondary" in rest:
        name, _, text = take("--secondary").partition("=")
        secondary.append(make_secondary(name.strip(), parse_permissions(text) or []))
    if any(not e["granted"] or not e["name"] for e in secondary):
        print("usage: --secondary <name>=<permissions>, comma-separated: {}".format(", ".join(PERMISSIONS)))
        return EXIT_USAGE
    release_any = "--any" in rest
    if release_any:
        rest.remove("--any")
    uproject = take("--uproject") or default_uproject()
    visible = "--visible" in rest
    if visible:
        rest.remove("--visible")
    nosound = "--nosound" in rest
    if nosound:
        rest.remove("--nosound")

    if command == "list":
        return cmd_list()
    if command == "running":
        return cmd_running(uproject)
    if command == "check" and len(rest) == 1:
        return cmd_check(uproject, rest[0])
    if command == "request" and requester and len(rest) == 2 and rest[0].isdigit() and parse_permissions(rest[1]):
        return cmd_request(requester, int(rest[0]), parse_permissions(rest[1]))
    if command == "request-close" and requester and len(rest) == 1 and rest[0].isdigit():
        return cmd_request_close(requester, int(rest[0]))
    if command in ("check", "request", "request-close"):
        print(USAGE)
        return EXIT_USAGE
    if release_any and owner:
        print("usage: --any and --owner exclude each other")
        return EXIT_USAGE
    if command == "release" and release_any:
        return cmd_release_any()
    if not owner:
        print("usage: --owner <name> is required, it is who may close the editor later")
        return EXIT_USAGE
    if command == "launch":
        return cmd_launch(owner, secondary, uproject, visible, nosound, extra_args)
    if command in ("grant", "revoke") and len(rest) in (2, 3) and rest[0].isdigit() and all(parse_permissions(p) for p in rest[2:]):
        permissions = parse_permissions(rest[2]) if len(rest) == 3 else None
        command_function = cmd_grant if command == "grant" else cmd_revoke
        return command_function(owner, int(rest[0]), rest[1], permissions)
    if command == "close" and len(rest) == 1 and rest[0].isdigit():
        return cmd_close(owner, int(rest[0]))
    if command == "release":
        return cmd_release(owner, uproject)

    print(USAGE)
    return EXIT_USAGE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
