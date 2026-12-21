"""
End-to-end LSP hover tests against the slang executable.

Launch the actual ``lsp --server`` executable, open a document via
``textDocument/didOpen``, send ``textDocument/hover`` requests and
validate the JSON-RPC responses.

Run with ``python -m pytest test/lsp``. All paths are derived from
``__file__`` so the process working directory is irrelevant.
"""

from __future__ import annotations

import os
import sys
from collections.abc import Iterator
from pathlib import Path

import pytest

# Resolve the test/lsp directory (where this file lives).
_HERE = Path(__file__).parent.resolve()

sys.path.insert(0, str(_HERE))  # ``import client`` works.

import client  # LspClient.

_exe = os.environ.get("SLANG_EXE_PATH")
if _exe:
    client.set_exe_path(_exe)


def _fixture_uri(name: str) -> str:
    return _fixture(name).as_uri()


def _fixture(name: str) -> Path:
    """Return the absolute path to *name* in the fixtures directory."""
    return _HERE / "fixtures" / name


@pytest.fixture
def lsp() -> Iterator[client.LspClient]:
    exe = client.get_exe_path()
    with client.LspClient.launch_server(Path(exe).absolute()) as server:
        assert server.wait_for_init(), f"Server failed to initialize using '{exe}'."
        server.send_notification(
            "workspace/didChangeConfiguration",
            {
                "settings": {
                    "slang": {
                        "searchPaths": [
                            str(_HERE.parents[1] / "lang"),
                            str(_HERE.parents[1] / "src" / "lang"),
                        ],
                    }
                }
            },
        )
        yield server


def _open_fixture(lsp: client.LspClient, name: str) -> str:
    """Open a fixture document and wait for its diagnostics notification."""
    text = _fixture(name).read_text(encoding="utf-8")
    uri = _fixture_uri(name)
    lsp.send_notification(
        "textDocument/didOpen",
        {"textDocument": {"uri": uri, "version": 1, "text": text}},
    )
    lsp.wait_for_diagnostics(timeout=2.0)
    return uri


def _hover(lsp: client.LspClient, uri: str, line: int, character: int) -> dict:
    response = lsp.send_request(
        "textDocument/hover",
        {
            "textDocument": {"uri": uri},
            "position": {"line": line, "character": character},
        },
    )
    assert response.get("jsonrpc") == "2.0"
    assert "error" not in response
    assert "result" in response
    return response["result"]


def test_hover_const(lsp: client.LspClient) -> None:
    uri = _open_fixture(lsp, "hover_test.sl")
    result = _hover(lsp, uri, line=8, character=7)
    assert result is not None
    assert result.get("contents")


def test_hover_function(lsp: client.LspClient) -> None:
    uri = _open_fixture(lsp, "hover_function.sl")
    result = _hover(lsp, uri, line=5, character=3)
    assert "fn myAdd(a: i32, b: i32) -> i32" in result["contents"]["value"]


def test_hover_variable(lsp: client.LspClient) -> None:
    uri = _open_fixture(lsp, "hover_test.sl")
    result = _hover(lsp, uri, line=11, character=8)
    assert "str" in result["contents"]["value"]


def test_hover_type(lsp: client.LspClient) -> None:
    uri = _open_fixture(lsp, "hover_test.sl")
    result = _hover(lsp, uri, line=8, character=16)
    # Builtin types render as the bare name.
    assert "i32" in result["contents"]["value"]
    assert "struct" not in result["contents"]["value"]


def test_hover_imported_function_and_type(lsp: client.LspClient) -> None:
    uri = _open_fixture(lsp, "hover_import.sl")
    source = _fixture("hover_import.sl").read_text(encoding="utf-8")
    function_line = next(
        i for i, line in enumerate(source.splitlines()) if "std::println" in line
    )
    function_character = source.splitlines()[function_line].index("println")
    function_result = _hover(lsp, uri, function_line, function_character)
    assert "fn println(" in function_result["contents"]["value"]
    assert "str" in function_result["contents"]["value"]
    assert "The string to print." in function_result["contents"]["value"]
    # The redundant kind word must not appear in the popup.
    assert "function" not in function_result["contents"]["value"]

    import_line = next(
        i for i, line in enumerate(source.splitlines()) if line.startswith("import")
    )
    import_character = source.splitlines()[import_line].index("std")
    import_result = _hover(lsp, uri, import_line, import_character)
    assert "module std" in import_result["contents"]["value"]
    assert "Standard Library." in import_result["contents"]["value"]

    type_line = next(
        i for i, line in enumerate(source.splitlines()) if "std::i32s" in line
    )
    type_character = source.splitlines()[type_line].index("i32s")
    type_result = _hover(lsp, uri, type_line, type_character)
    assert "struct std::i32s" in type_result["contents"]["value"]
    assert "Wrapper around i32." in type_result["contents"]["value"]


def test_hover_main_hello_world(lsp: client.LspClient) -> None:
    path = _HERE.parents[1] / "examples" / "hello_world.sl"
    uri = path.as_uri()
    text = path.read_text(encoding="utf-8")
    lsp.send_notification(
        "textDocument/didOpen",
        {"textDocument": {"uri": uri, "version": 1, "text": text}},
    )
    lsp.wait_for_diagnostics(timeout=2.0)

    line = next(i for i, l in enumerate(text.splitlines()) if l.startswith("fn main"))
    character = text.splitlines()[line].index("main")
    result = _hover(lsp, uri, line, character)
    assert result is not None
    assert "fn main(args: str[]) -> i32" in result["contents"]["value"]

    parameter_character = text.splitlines()[line].index("args")
    parameter_result = _hover(lsp, uri, line, parameter_character)
    assert "args: str[]" in parameter_result["contents"]["value"]


def test_hover_unknown_position(lsp: client.LspClient) -> None:
    uri = _open_fixture(lsp, "hover_test.sl")
    result = _hover(lsp, uri, line=9, character=0)
    assert result in (None, {})


def test_hover_struct_member_and_array_length(lsp: client.LspClient) -> None:
    uri = _fixture_uri("hover_struct_member.sl")
    source = (
        "struct Point {\n"
        "    x: i32,\n"
        "    y: f32\n"
        "};\n"
        "fn main(args: str[]) -> i32 {\n"
        "    let p: Point = Point { x: 1, y: 2.0 as f32 };\n"
        "    let _x: i32 = p.x;\n"
        "    return args.length;\n"
        "}\n"
    )
    lsp.send_notification(
        "textDocument/didOpen",
        {"textDocument": {"uri": uri, "version": 1, "text": source}},
    )
    lsp.wait_for_diagnostics(timeout=2.0)

    member_res = _hover(lsp, uri, line=6, character=20)
    assert "Point.x" in member_res["contents"]["value"]
    assert "i32" in member_res["contents"]["value"]

    len_res = _hover(lsp, uri, line=7, character=16)
    assert "str[].length" in len_res["contents"]["value"]
    assert "i32" in len_res["contents"]["value"]


def test_hover_macro_and_variable_after_macro(lsp: client.LspClient) -> None:
    uri = _open_fixture(lsp, "hover_macro.sl")
    source = _fixture("hover_macro.sl").read_text(encoding="utf-8")
    lines = source.splitlines()

    # Hovering the std::format! macro invocation shows the macro's doc.
    fmt_line = next(
        i
        for i, line in enumerate(lines)
        if "format!" in line and not line.strip().startswith("//")
    )
    fmt_character = lines[fmt_line].index("format!") + 3
    fmt_res = _hover(lsp, uri, fmt_line, fmt_character)
    assert "format!" in fmt_res["contents"]["value"]
    assert "String formatting macro." in fmt_res["contents"]["value"]

    # A macro invocation must not abort the analysis: the variable after
    # the macro call still resolves its type, both at declaration and use.
    decl_line = next(
        i
        for i, line in enumerate(lines)
        if "cur_bytes: i32" in line and not line.strip().startswith("//")
    )
    decl_character = lines[decl_line].index("cur_bytes") + 4
    decl_res = _hover(lsp, uri, decl_line, decl_character)
    assert "cur_bytes: i32" in decl_res["contents"]["value"]

    use_line = next(
        i
        for i, line in enumerate(lines)
        if line.strip().startswith("return cur_bytes")
    )
    use_character = lines[use_line].index("cur_bytes") + 4
    use_res = _hover(lsp, uri, use_line, use_character)
    assert "cur_bytes: i32" in use_res["contents"]["value"]
