"""Private hosted fixture: bounded explicit selection via actual Writer UNO.

This is not an extension or a global automatic input adapter. The caller
owns the unsaved synthetic blank document, sets a known selection, and
compares its full synthetic model outside the correction operation.
"""
import ctypes
import os
from pathlib import Path
import re
import sys

WORD = re.compile(r"(?:[a-zA-Z]{2,40}|[а-яА-ЯёЁ]{2,40})\Z")


class ExactCore:
    def __init__(self):
        if os.environ.get("GITHUB_ACTIONS") != "true" or os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted":
            raise RuntimeError("PRIVATE_HOSTED_FIXTURE_REQUIRED")
        path = Path(os.environ["CYBTYPE_WRITER_CORE"]).resolve()
        expected = Path(os.environ["RUNNER_TEMP"]).resolve() / "cybtype-writer-core/release/libcybtype_core.so"
        if path != expected or not path.is_file() or sys.byteorder != "little":
            raise RuntimeError("EXACT_FIXTURE_CORE_REQUIRED")
        self.lib = ctypes.CDLL(str(path))
        self.correct = self.lib.cybtype_correct_utf16
        self.correct.argtypes = [ctypes.POINTER(ctypes.c_uint16), ctypes.c_uint32,
                                 ctypes.POINTER(ctypes.c_uint16), ctypes.c_uint32,
                                 ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint32)]
        self.correct.restype = ctypes.c_int32

    def replacement(self, raw):
        if not WORD.fullmatch(raw):
            return None
        src = (raw + " ").encode("utf-16-le")
        count = len(src) // 2
        original = (ctypes.c_uint16 * count).from_buffer_copy(src)
        output = (ctypes.c_uint16 * 80)()
        flags = ctypes.c_uint32()
        written = self.correct(original, count, output, 80, 2, ctypes.byref(flags))
        if not 0 < written <= 80 or not flags.value & 2:
            return None
        result = ctypes.string_at(output, written * 2).decode("utf-16-le", errors="strict")
        if not result.endswith(" "):
            return None
        value = result[:-1]
        if not WORD.fullmatch(value) or len(value) != len(raw):
            return None  # exact equal-length single token only
        return value


def selected_range(doc, controller, desktop):
    if (desktop.getCurrentComponent() != doc or doc.getURL() != "" or
        doc.isReadonly() or controller.getModel() != doc):
        return None
    # Nothing reads the rest of the document. The actual selection must be
    # one exact range in the same main body and agree with the view cursor.
    selection = controller.getSelection()
    view = controller.getViewCursor()
    if selection is None or selection.getCount() != 1 or view.isCollapsed():
        return None
    selected = selection.getByIndex(0)
    body = doc.getText()
    if selected.getText() != body or view.getText() != body:
        return None
    if body.compareRegionStarts(selected, view) != 0 or body.compareRegionEnds(selected, view) != 0:
        return None
    return selected


def try_explicit_selection(doc, controller, desktop, core):
    selected = selected_range(doc, controller, desktop)
    if selected is None:
        return False
    raw = selected.getString()
    if not WORD.fullmatch(raw):
        return False
    replacement = core.replacement(raw)
    if replacement is None:
        return False
    body = doc.getText()
    # Hold a range marker only for this one synchronous user-command-shaped
    # fixture operation; recheck selection and text immediately before edit.
    latest = selected_range(doc, controller, desktop)
    if (latest is None or latest.getString() != raw or
        body.compareRegionStarts(selected, latest) != 0 or body.compareRegionEnds(selected, latest) != 0):
        return False
    weight = latest.getPropertyValue("CharWeight")
    state = latest.getPropertyState("CharWeight")
    if weight not in (100.0, 150.0) or getattr(state, "value", "") == "AMBIGUOUS_VALUE":
        return False
    manager = doc.getUndoManager()
    manager.enterUndoContext("CybType synthetic selection")
    try:
        current = selected_range(doc, controller, desktop)
        if (current is None or current.getString() != raw or
            body.compareRegionStarts(latest, current) != 0 or body.compareRegionEnds(latest, current) != 0 or
            current.getPropertyValue("CharWeight") != weight or current.getPropertyState("CharWeight") != state):
            return False
        current.setString(replacement)
    finally:
        manager.leaveUndoContext()
    return True


def run_selection_fixture(doc, controller, desktop):
    core = ExactCore()

    def stage(label):
        print(label, flush=True)

    def set_fixture(raw):
        if desktop.getCurrentComponent() != doc or doc.getURL() != "":
            raise RuntimeError("OWN_WRITER_MODEL_CHANGED")
        body = doc.getText()
        body.setString("before " + raw + " after")
        cursor = body.createTextCursor()
        cursor.gotoStart(False)
        cursor.goRight(len("before "), False)
        cursor.goRight(len(raw), True)
        cursor.CharWeight = 150.0
        controller.select(cursor)
        if controller.getViewCursor().getString() != raw:
            raise RuntimeError("EXACT_SYNTHETIC_SELECTION_UNAVAILABLE")

    for raw, corrected in (("ghbdtn", "привет"), ("recieve", "receive")):
        set_fixture(raw)
        if not try_explicit_selection(doc, controller, desktop, core):
            raise RuntimeError("EXPLICIT_SELECTION_NOT_APPLIED")
        if doc.getText().getString() != "before " + corrected + " after":
            raise RuntimeError("EXPLICIT_SELECTION_MODEL_MISMATCH")
        cursor = doc.getText().createTextCursor()
        cursor.gotoStart(False)
        cursor.goRight(len("before "), False)
        cursor.goRight(len(corrected), True)
        if cursor.getPropertyValue("CharWeight") != 150.0:
            raise RuntimeError("EXPLICIT_SELECTION_STYLE_MISMATCH")
        stage("SELECTION_EXACT_CORRECTION_AND_STYLE")
        manager = doc.getUndoManager()
        if not manager.isUndoPossible():
            raise RuntimeError("EXPLICIT_SELECTION_UNDO_UNAVAILABLE")
        manager.undo()
        if doc.getText().getString() != "before " + raw + " after":
            raise RuntimeError("EXPLICIT_SELECTION_UNDO_MISMATCH")
        cursor = doc.getText().createTextCursor()
        cursor.gotoStart(False)
        cursor.goRight(len("before "), False)
        cursor.goRight(len(raw), True)
        if cursor.getPropertyValue("CharWeight") != 150.0:
            raise RuntimeError("EXPLICIT_SELECTION_UNDO_STYLE_MISMATCH")
        stage("SELECTION_EXACT_NATIVE_UNDO")
    for raw in ("ghbdtn42", "hello.txt", "hello", "docment"):
        set_fixture(raw)
        if try_explicit_selection(doc, controller, desktop, core):
            raise RuntimeError("UNSUPPORTED_SELECTION_CHANGED")
        if doc.getText().getString() != "before " + raw + " after":
            raise RuntimeError("UNSUPPORTED_SELECTION_MODEL_CHANGED")
    stage("SELECTION_UNSUPPORTED_LITERAL")
    set_fixture("ghbdtn")
    controller.getViewCursor().collapseToEnd()
    if try_explicit_selection(doc, controller, desktop, core):
        raise RuntimeError("COLLAPSED_SELECTION_CHANGED")
    if doc.getText().getString() != "before ghbdtn after":
        raise RuntimeError("COLLAPSED_SELECTION_MODEL_CHANGED")
    stage("SELECTION_COLLAPSED_LITERAL")
    stage("WRITER_EXPLICIT_SELECTION_FIXTURE_COMPLETE")
