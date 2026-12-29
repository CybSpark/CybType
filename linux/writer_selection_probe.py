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
STYLE_PROPERTIES = ("CharWeight", "CharPosture", "CharFontName", "CharHeight",
                    "CharColor", "CharBackColor", "CharUnderline", "CharStrikeout",
                    "CharStyleName", "HyperLinkURL")


def uniform_style(selected):
    # Missing/ambiguous explicit properties fail closed. This is a bounded
    # fixture policy, not a proof of every Writer rich-text feature.
    values = []
    for name in STYLE_PROPERTIES:
        state = selected.getPropertyState(name)
        if getattr(state, "value", "") not in ("DIRECT_VALUE", "DEFAULT_VALUE"):
            return None
        value = selected.getPropertyValue(name)
        if name == "HyperLinkURL" and value != "":
            return None
        values.append((name, state.value, value))
    return tuple(values)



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


def metadata_presence(doc):
    # For text fields, XEnumerationAccess.hasElements may describe the
    # collection rather than whether a field currently exists. Ask only
    # hasMoreElements on a fresh enumeration, never advance/read objects.
    result = {}
    for key, getter in (("SECTIONS", "getTextSections"), ("TABLES", "getTextTables"),
                        ("FIELDS", "getTextFields"), ("FRAMES", "getTextFrames")):
        try:
            collection = getattr(doc, getter)()
            if collection is None:
                result[key] = None
            elif key == "FIELDS":
                result[key] = bool(collection.createEnumeration().hasMoreElements())
            else:
                result[key] = bool(collection.hasElements())
        except Exception:
            result[key] = None
    return result


def plain_document_metadata(doc):
    # Presence-only metadata; unknown also refuses before selection read.
    return all(value is False for value in metadata_presence(doc).values())


def selected_range(doc, controller, desktop):
    if (desktop.getCurrentComponent() != doc or doc.getURL() != "" or
        doc.isReadonly() or controller.getModel() != doc or not plain_document_metadata(doc)):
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
    body = doc.getText()
    # An independent cursor marks the original range; do not rely on a
    # view-selection proxy staying unchanged while the core runs.
    original_range = body.createTextCursorByRange(selected)
    if (original_range.getString() != raw or
        body.compareRegionStarts(original_range, selected) != 0 or
        body.compareRegionEnds(original_range, selected) != 0):
        return False
    style_before = uniform_style(original_range)
    if style_before is None:
        return False
    replacement = core.replacement(raw)
    if replacement is None:
        return False
    latest = selected_range(doc, controller, desktop)
    if (latest is None or latest.getString() != raw or
        body.compareRegionStarts(original_range, latest) != 0 or body.compareRegionEnds(original_range, latest) != 0 or
        uniform_style(latest) != style_before):
        return False
    style = style_before
    manager = doc.getUndoManager()
    manager.enterUndoContext("CybType synthetic selection")
    try:
        current = selected_range(doc, controller, desktop)
        if (current is None or current.getString() != raw or
            body.compareRegionStarts(original_range, current) != 0 or body.compareRegionEnds(original_range, current) != 0 or
            uniform_style(current) != style):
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
        cursor.CharColor = 0x336699
        cursor.CharHeight = 13.0
        controller.select(cursor)
        if controller.getViewCursor().getString() != raw:
            raise RuntimeError("EXACT_SYNTHETIC_SELECTION_UNAVAILABLE")

    for raw, corrected in (("ghbdtn", "привет"), ("recieve", "receive")):
        set_fixture(raw)
        selected = selected_range(doc, controller, desktop)
        if selected is None:
            for key, value in metadata_presence(doc).items():
                stage("FIXTURE_METADATA_" + key + ("_UNKNOWN" if value is None else "_PRESENT" if value else "_EMPTY"))
            raise RuntimeError("PLAIN_SYNTHETIC_SELECTION_NOT_CONFIRMED")
        expected_style = uniform_style(selected)
        if expected_style is None:
            raise RuntimeError("SYNTHETIC_UNIFORM_STYLE_UNAVAILABLE")
        if not try_explicit_selection(doc, controller, desktop, core):
            raise RuntimeError("EXPLICIT_SELECTION_NOT_APPLIED")
        if doc.getText().getString() != "before " + corrected + " after":
            raise RuntimeError("EXPLICIT_SELECTION_MODEL_MISMATCH")
        cursor = doc.getText().createTextCursor()
        cursor.gotoStart(False)
        cursor.goRight(len("before "), False)
        cursor.goRight(len(corrected), True)
        if uniform_style(cursor) != expected_style:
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
        if uniform_style(cursor) != expected_style:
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

    # Mixed attributes must not be flattened, even though the token is known.
    set_fixture("ghbdtn")
    body = doc.getText()
    initial = body.createTextCursor()
    initial.gotoStart(False)
    initial.goRight(len("before "), False)
    initial.goRight(3, True)
    initial.CharWeight = 100.0
    mixed = body.createTextCursor()
    mixed.gotoStart(False)
    mixed.goRight(len("before "), False)
    mixed.goRight(6, True)
    controller.select(mixed)
    actual_mixed = selected_range(doc, controller, desktop)
    if actual_mixed is None or uniform_style(actual_mixed) is not None:
        raise RuntimeError("MIXED_SELECTION_METADATA_UNVERIFIED")
    if try_explicit_selection(doc, controller, desktop, core):
        raise RuntimeError("MIXED_SELECTION_CHANGED")
    if body.getString() != "before ghbdtn after":
        raise RuntimeError("MIXED_SELECTION_MODEL_CHANGED")
    stage("SELECTION_MIXED_STYLE_LITERAL")

    set_fixture("ghbdtn")
    link = selected_range(doc, controller, desktop)
    if link is None:
        raise RuntimeError("HYPERLINK_SELECTION_UNAVAILABLE")
    link.HyperLinkURL = "https://example.invalid/"
    if try_explicit_selection(doc, controller, desktop, core):
        raise RuntimeError("HYPERLINK_SELECTION_CHANGED")
    if body.getString() != "before ghbdtn after" or link.HyperLinkURL != "https://example.invalid/":
        raise RuntimeError("HYPERLINK_SELECTION_MODEL_CHANGED")
    stage("SELECTION_HYPERLINK_LITERAL")

    # Simulate host-driven change during the synchronous computation using
    # two identical raw words in our synthetic document. Same text alone
    # cannot authorize a different occurrence.
    body = doc.getText()
    body.setString("ghbdtn before ghbdtn")
    first = body.createTextCursor()
    first.gotoStart(False)
    first.goRight(6, True)
    controller.select(first)

    class MoveSelection:
        called = False

        def replacement(self, raw):
            self.called = True
            result = core.replacement(raw)
            other = body.createTextCursor()
            other.gotoEnd(False)
            other.goLeft(6, True)
            controller.select(other)
            return result

    moved = MoveSelection()
    if try_explicit_selection(doc, controller, desktop, moved):
        raise RuntimeError("STALE_SAME_WORD_SELECTION_CHANGED")
    if not moved.called:
        raise RuntimeError("STALE_TEST_NOT_REACHED")
    if body.getString() != "ghbdtn before ghbdtn":
        raise RuntimeError("STALE_SAME_WORD_MODEL_CHANGED")
    stage("SELECTION_MOVED_SAME_WORD_REFUSED")

    set_fixture("ghbdtn")

    class ChangeSelectedText:
        def replacement(self, raw):
            result = core.replacement(raw)
            host_selection = selected_range(doc, controller, desktop)
            if host_selection is None:
                raise RuntimeError("HOST_FIXTURE_SELECTION_UNAVAILABLE")
            host_selection.setString("abcdef")
            return result

    if try_explicit_selection(doc, controller, desktop, ChangeSelectedText()):
        raise RuntimeError("STALE_HOST_EDIT_OVERWRITTEN")
    if body.getString() != "before abcdef after":
        raise RuntimeError("STALE_HOST_EDIT_MODEL_CHANGED")
    stage("SELECTION_EXTERNAL_EDIT_REFUSED")

    # Separate actual Writer object fixtures. Refuse on metadata presence
    # before reading even the selected text. Do not query their contents.
    set_fixture("ghbdtn")
    body = doc.getText()
    append = body.createTextCursor()
    append.gotoEnd(False)
    field = doc.createInstance("com.sun.star.text.TextField.PageNumber")
    body.insertTextContent(append, field, False)
    before = body.getString()  # our synthetic fixture only
    if metadata_presence(doc)["FIELDS"] is not True or plain_document_metadata(doc):
        raise RuntimeError("FIELD_METADATA_NOT_OBSERVED")
    if try_explicit_selection(doc, controller, desktop, core) or body.getString() != before:
        raise RuntimeError("FIELD_DOCUMENT_CHANGED")
    stage("SELECTION_FIELD_DOCUMENT_REFUSED")
    body.removeTextContent(field)

    set_fixture("ghbdtn")
    append = body.createTextCursor()
    append.gotoEnd(False)
    table = doc.createInstance("com.sun.star.text.TextTable")
    table.initialize(1, 1)
    body.insertTextContent(append, table, False)
    cell = table.getCellByName("A1")
    cell.setString("ghbdtn")
    before = body.getString()
    if not doc.getTextTables().hasElements() or plain_document_metadata(doc):
        raise RuntimeError("TABLE_METADATA_NOT_OBSERVED")
    if try_explicit_selection(doc, controller, desktop, core) or body.getString() != before or cell.getString() != "ghbdtn":
        raise RuntimeError("TABLE_DOCUMENT_CHANGED")
    stage("SELECTION_TABLE_DOCUMENT_REFUSED")
    body.removeTextContent(table)

    set_fixture("ghbdtn")
    target = body.createTextCursor()
    target.gotoStart(False)
    target.goRight(len("before "), False)
    target.goRight(6, True)
    section = doc.createInstance("com.sun.star.text.TextSection")
    body.insertTextContent(target, section, True)
    section.IsProtected = True
    before = body.getString()
    if not doc.getTextSections().hasElements() or not section.IsProtected or plain_document_metadata(doc):
        raise RuntimeError("PROTECTED_SECTION_METADATA_NOT_OBSERVED")
    if try_explicit_selection(doc, controller, desktop, core) or body.getString() != before or not section.IsProtected:
        raise RuntimeError("PROTECTED_SECTION_DOCUMENT_CHANGED")
    stage("SELECTION_PROTECTED_SECTION_DOCUMENT_REFUSED")
    stage("WRITER_EXPLICIT_SELECTION_FIXTURE_COMPLETE")
