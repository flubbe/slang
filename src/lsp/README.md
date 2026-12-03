# Language Server

The `slang` language server implements the Language Server Protocol over
stdin/stdout. It is launched by the command line interface (`slang lsp`); the
entry point lives in [../commandline/lsp.cpp](../commandline/lsp.cpp) and the
protocol logic in this directory.

## Capabilities

- JSON-RPC 2.0 framing and message handling (`Content-Length` headers, UTF-8
  content lengths, error responses).
- Lifecycle: `initialize`/`initialized`, `shutdown`/`exit` with correct exit
  codes.
- Document synchronization with full-document sync
  (`textDocumentSync: Full`).
- Diagnostics (parse, name resolution, type checking) published on
  open/change, cleared on success and close.
- Navigation: go to definition, find references, document symbols.
- Editor assistance: hover (signatures and doc comments, including module
  hover with file-level docs from module sources), completion, signature help.
- Document formatting.

Positions and ranges use UTF-16 code units, matching the LSP default.

## Configuration

When used with the VS Code extension
([vscode/slang-language-support](../../vscode/slang-language-support)), the
server receives its settings through `workspace/didChangeConfiguration` and
`workspace/configuration`:

- `slang.languageServer.path` — path to the `slang` binary that runs the
  server.
- `slang.searchPaths` — directories searched for `.sl` source files during
  cross-file navigation and import resolution. Changes apply without a
  restart.
- `slang.includeWorkspaceFolders` — when enabled (the default), workspace
  folders are used as search paths in addition to `slang.searchPaths`.

## Gaps and limitations

- Synchronous request handling: documents are recompiled on every change, so
  typing latency grows with file size.
- No incremental document sync, no `$/cancelRequest` handling.
- No code actions yet.
- No semantic rename: the rename provider is disabled until workspace-wide
  rename is implemented.
- Cross-file navigation relies on configurable search paths
  (`workspace/didChangeConfiguration`) rather than workspace-aware project
  loading.
- No malformed-wire integration coverage and no VS Code extension smoke test
  in CI yet.
