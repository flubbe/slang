# Slang Language Support

VS Code extension for Slang (`.sl`) files.

## Current Features

- TextMate-based syntax highlighting
- Language configuration (comments, brackets, auto-closing pairs)
- Language server integration (diagnostics, go to definition, find references,
  document symbols, hover, completion, signature help, formatting)

## Configuration

| Setting | Default | Description |
| --- | --- | --- |
| `slang.languageServer.path` | `slang` | Path to the `slang` binary that runs the language server. |
| `slang.searchPaths` | `[]` | Additional search paths for `.sl` source files used by the language server, for cross-file navigation and imports. |
| `slang.includeWorkspaceFolders` | `true` | Automatically use workspace folders as search paths, in addition to `slang.searchPaths`. |

The search paths are forwarded to the language server and can be changed at
any time; the server picks up new values without a restart.

## Development Setup

```bash
npm install
```

Press `F5` in VS Code to launch an Extension Development Host.

To build and install the extension, use

```bash
npm install -g @vscode/vsce
vsce package
```

and install the resulting `slang-language-support-X.Y.Z.vsix` file in VS code.
