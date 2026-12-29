"""Private hosted CI-only LibreOffice Writer app-local AutoCorrect research.

No production adapter, global keyboard input, user profile, real document,
network UNO listener, or vendor dictionary in the repository. The test only
opens a blank document through its own random local UNO pipe.
"""
import hashlib
import os
from pathlib import Path, PurePosixPath
import secrets
import signal
import subprocess
import tempfile
import time
import xml.etree.ElementTree as ET
import zipfile

RULES = {"ghbdtn": "привет", "cybfixture": "cybspark fixture"}
NS = "http://openoffice.org/2001/block-list"
DOC_LIST = "DocumentList.xml"


def stage(name):
    print(name, flush=True)


def require_fixture():
    if os.environ.get("GITHUB_ACTIONS") != "true" or os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted":
        raise RuntimeError("PRIVATE_HOSTED_FIXTURE_REQUIRED")
    if not os.environ.get("DISPLAY") or not os.environ.get("RUNNER_TEMP"):
        raise RuntimeError("PRIVATE_DISPLAY_AND_TEMP_REQUIRED")


def vendor_archive():
    for path in (Path("/usr/lib/libreoffice/share/autocorr/acor_en-US.dat"),
                 Path("/usr/share/libreoffice/share/autocorr/acor_en-US.dat")):
        if path.is_file() and path.stat().st_size <= 8 * 1024 * 1024:
            return path
    raise RuntimeError("INSTALLED_EN_US_AUTOCORRECT_UNAVAILABLE")


def stage_archive(source, target):
    """Adapt only the installed archive inside the disposable profile."""
    before = hashlib.sha256(source.read_bytes()).digest()
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.exists():
        raise RuntimeError("FRESH_PROFILE_ARCHIVE_REQUIRED")
    with zipfile.ZipFile(source) as src:
        items = src.infolist()
        names = [entry.filename for entry in items]
        if (len(items) > 1024 or len(names) != len(set(names)) or DOC_LIST not in names or
            sum(entry.file_size for entry in items) > 16 * 1024 * 1024):
            raise RuntimeError("UNVERIFIED_INSTALLED_ARCHIVE")
        for entry in items:
            p = PurePosixPath(entry.filename)
            if p.is_absolute() or ".." in p.parts or entry.flag_bits & 1:
                raise RuntimeError("UNVERIFIED_INSTALLED_ENTRY")
        raw = src.read(DOC_LIST)
        if b"<!DOCTYPE" in raw.upper() or b"<!ENTITY" in raw.upper():
            raise RuntimeError("UNVERIFIED_XML")
        root = ET.fromstring(raw)
        tag = "{" + NS + "}"
        if root.tag != tag + "block-list" or not len(root):
            raise RuntimeError("UNVERIFIED_BLOCK_LIST_SCHEMA")
        key_attr = tag + "abbreviated-name"
        value_attr = tag + "name"
        keys = set()
        for child in root:
            if child.tag != tag + "block" or key_attr not in child.attrib or value_attr not in child.attrib:
                raise RuntimeError("UNVERIFIED_BLOCK_SCHEMA")
            keys.add(child.attrib[key_attr].casefold())
        if set(RULES) & keys:
            raise RuntimeError("BASELINE_RULE_COLLISION")
        for key, value in RULES.items():
            ET.SubElement(root, tag + "block", {key_attr: key, value_attr: value})
        ET.register_namespace("block-list", NS)
        new_xml = ET.tostring(root, encoding="utf-8", xml_declaration=True)
        with zipfile.ZipFile(target, "x") as dst:
            for entry in items:
                dst.writestr(entry, new_xml if entry.filename == DOC_LIST else src.read(entry))
    with zipfile.ZipFile(target) as dst:
        if dst.testzip() is not None or len(dst.namelist()) != len(items):
            raise RuntimeError("ISOLATED_ARCHIVE_INVALID")
        generated = ET.fromstring(dst.read(DOC_LIST))
        for key, value in RULES.items():
            matches = [e for e in generated if e.attrib.get(key_attr) == key]
            if len(matches) != 1 or matches[0].attrib.get(value_attr) != value:
                raise RuntimeError("ISOLATED_RULE_MISMATCH")
    if hashlib.sha256(source.read_bytes()).digest() != before:
        raise RuntimeError("INSTALLED_ARCHIVE_CHANGED")
    stage("ISOLATED_ORIGINAL_RULES_STAGED_VENDOR_UNCHANGED")


def own_profile_env(root):
    env = dict(os.environ)
    for name, folder in (("HOME", "home"), ("XDG_CONFIG_HOME", "config"),
                         ("XDG_CACHE_HOME", "cache"), ("XDG_DATA_HOME", "data"),
                         ("XDG_RUNTIME_DIR", "runtime")):
        p = root / folder
        p.mkdir(mode=0o700)
        env[name] = str(p)
    env["SAL_USE_VCLPLUGIN"] = "gen"
    return env


def property_value(uno, name, value):
    prop = uno.createUnoStruct("com.sun.star.beans.PropertyValue")
    prop.Name, prop.Value = name, value
    return prop


def writer_case(root, profile, trial):
    import uno
    env = own_profile_env(root)
    pipe = "cybtype_fixture_" + secrets.token_hex(16)
    accept = "pipe,name=" + pipe + ";urp;StarOffice.ServiceManager"
    cmd = ["soffice", "-env:UserInstallation=" + profile.as_uri(),
           "--accept=" + accept, "--nologo", "--nodefault", "--norestore",
           "--nofirststartwizard"]
    proc = subprocess.Popen(cmd, env=env, start_new_session=True,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    doc = None
    desktop = None
    try:
        local = uno.getComponentContext()
        resolver = local.ServiceManager.createInstanceWithContext("com.sun.star.bridge.UnoUrlResolver", local)
        deadline = time.monotonic() + 30
        ctx = None
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise RuntimeError("OWN_WRITER_PROCESS_EXITED")
            try:
                ctx = resolver.resolve("uno:pipe,name=" + pipe + ";urp;StarOffice.ComponentContext")
                break
            except Exception:
                time.sleep(0.25)
        if ctx is None:
            raise RuntimeError("OWN_UNO_PIPE_UNAVAILABLE")
        sm = ctx.ServiceManager
        desktop = sm.createInstanceWithContext("com.sun.star.frame.Desktop", ctx)
        if desktop.getComponents().hasElements():
            raise RuntimeError("FRESH_WRITER_COMPONENT_REQUIRED")
        doc = desktop.loadComponentFromURL("private:factory/swriter", "_blank", 0, ())
        if doc is None or doc.getURL() != "" or doc.getText().getString() != "":
            raise RuntimeError("FRESH_BLANK_WRITER_REQUIRED")
        controller = doc.getCurrentController()
        if controller.getModel() != doc or desktop.getCurrentComponent() != doc:
            raise RuntimeError("OWN_WRITER_MODEL_NOT_CONFIRMED")
        locale = uno.createUnoStruct("com.sun.star.lang.Locale")
        locale.Language, locale.Country = "en", "US"
        cursor = controller.getViewCursor()
        cursor.CharLocale = locale
        provider = sm.createInstanceWithContext("com.sun.star.configuration.ConfigurationProvider", ctx)
        cfg = provider.createInstanceWithArguments(
            "com.sun.star.configuration.ConfigurationAccess",
            (property_value(uno, "nodepath", "/org.openoffice.Office.Common/AutoCorrect"),))
        if not cfg.getPropertyValue("UseReplacementTable"):
            raise RuntimeError("REPLACEMENT_TABLE_DISABLED")
        test = sm.createInstanceWithContext("com.sun.star.ui.test.UITest", ctx)
        if test is None:
            raise RuntimeError("WRITER_UI_TEST_SERVICE_UNAVAILABLE")
        controller.getFrame().getContainerWindow().setFocus()
        editor = test.getTopFocusWindow().getChild("writer_edit")
        stage("OWN_BLANK_WRITER_UI_READY")
        def assert_own():
            if desktop.getCurrentComponent() != doc or doc.getURL() != "":
                raise RuntimeError("OWN_WRITER_MODEL_CHANGED")

        def type_known(text):
            # Each actual UI object TYPE action is one known synthetic
            # character; no paste, hooks or arbitrary keyboard target.
            for ch in text:
                assert_own()
                editor.executeAction("TYPE", (property_value(uno, "TEXT", ch),))
            assert_own()
            return doc.getText().getString()

        def reset_own_doc():
            # Only this exact generated unsaved fixture document.
            assert_own()
            doc.getText().setString("")
            view = controller.getViewCursor()
            view.gotoStart(False)
            view.CharLocale = locale
            if doc.getText().getString() != "":
                raise RuntimeError("SYNTHETIC_RESET_FAILED")

        def possible_sentence_start(text):
            return {text, text[0].upper() + text[1:]}

        value = type_known("hello ghbdtn cybfixture cybother ")
        expected = ("hello привет cybspark fixture cybother " if trial
                    else "hello ghbdtn cybfixture cybother ")
        accepted = {expected, expected[0].upper() + expected[1:]}
        if value not in accepted:
            # Print only a fixed diagnostic category, not any document text.
            if trial and value in {"hello ghbdtn cybfixture cybother ", "Hello ghbdtn cybfixture cybother "}:
                stage("TRIAL_LITERAL_NO_CORRECTION")
            else:
                stage("UNEXPECTED_SYNTHETIC_MODEL")
            raise RuntimeError("WRITER_FIXTURE_MODEL_MISMATCH")
        stage("TRIAL_EXACT_APP_LOCAL_CORRECTION" if trial else "BASELINE_LITERAL")

        # Compare actual built-in Undo and intentionally risky contexts,
        # not a promise that a replacement table is a safe smart adapter.
        if trial:
            reset_own_doc()
            if type_known("hello ghbdtn ") not in possible_sentence_start("hello привет "):
                raise RuntimeError("TRIAL_IMMEDIATE_CORRECTION_NOT_REPRODUCED")
            stage("TRIAL_IMMEDIATE_CORRECTION_REPRODUCED")
            assert_own()
            if test.executeCommand(".uno:Undo"):
                assert_own()
                undone = doc.getText().getString()
                raw_undo = possible_sentence_start("hello ghbdtn ") | possible_sentence_start("hello ghbdtn")
                if undone in raw_undo:
                    stage("TRIAL_NATIVE_UNDO_RESTORED_EXACT_RAW")
                else:
                    stage("TRIAL_SINGLE_EDIT_UNDO_NOT_ESTABLISHED")
            else:
                stage("TRIAL_NATIVE_UNDO_COMMAND_UNAVAILABLE")

        # Every probe starts in the same known blank test document. A
        # dangerous replacement in technical text is a production blocker,
        # even though we are only checking synthetic material here.
        for key, raw, repaired in (
            ("TECHNICAL", "git ghbdtn ", "git привет "),
            ("URL", "https://example.invalid/ghbdtn ", "https://example.invalid/привет "),
            ("EMAIL", "ghbdtn@example.invalid ", "привет@example.invalid "),
        ):
            reset_own_doc()
            outcome = type_known(raw)
            if outcome in possible_sentence_start(raw):
                stage(("TRIAL_" if trial else "BASELINE_") + key + "_LITERAL")
            elif trial and outcome in possible_sentence_start(repaired):
                stage("TRIAL_" + key + "_CORRECTION_BLOCKER")
            else:
                stage(("TRIAL_" if trial else "BASELINE_") + key + "_UNVERIFIED_MODEL")
        if not trial:
            from writer_selection_probe import run_selection_fixture
            run_selection_fixture(doc, controller, desktop)
        doc.setModified(False)
        doc.close(True)
        doc = None
        if not desktop.terminate():
            raise RuntimeError("OWN_WRITER_TERMINATION_REFUSED")
        desktop = None
        proc.wait(timeout=15)
    finally:
        if doc is not None:
            try:
                doc.setModified(False)
                doc.close(True)
            except Exception:
                pass
        if desktop is not None:
            try:
                desktop.terminate()
            except Exception:
                pass
        if proc.poll() is None:
            # This group was created by our own Popen call and has no user apps.
            try:
                os.killpg(proc.pid, signal.SIGTERM)
                proc.wait(timeout=5)
            except (ProcessLookupError, subprocess.TimeoutExpired):
                if proc.poll() is None:
                    os.killpg(proc.pid, signal.SIGKILL)
                    proc.wait(timeout=5)


def main():
    require_fixture()
    with tempfile.TemporaryDirectory(prefix="cybtype-writer-", dir=os.environ["RUNNER_TEMP"]) as folder:
        root = Path(folder)
        source = vendor_archive()
        before = hashlib.sha256(source.read_bytes()).digest()
        for trial in (False, True):
            case = root / ("trial" if trial else "baseline")
            case.mkdir(mode=0o700)
            profile = case / "profile"
            if trial:
                stage_archive(source, profile / "user/autocorr/acor_en-US.dat")
            writer_case(case, profile, trial)
        if hashlib.sha256(source.read_bytes()).digest() != before:
            raise RuntimeError("INSTALLED_ARCHIVE_CHANGED")
        stage("WRITER_PRIVATE_PROFILE_FIXTURE_COMPLETE")


if __name__ == "__main__":
    main()
