/*
 * Check the TextMate grammar by tokenizing sample code with VS Code's
 * TextMate engine (vscode-textmate + vscode-oniguruma).
 *
 * Each line of a sample file is annotated with a comment directive
 * listing required scopes for that line:
 *
 *   // @scopes storage.type.builtin entity.name.type
 *
 * Usage: node scripts/check-grammar.js [sample-file.sl ...]
 */

const fs = require('fs');
const path = require('path');
const vt = require('vscode-textmate');
const oniguruma = require('vscode-oniguruma');

const grammarPath = path.join(__dirname, '..', 'syntaxes', 'slang-scripting.tmLanguage.json');

const wasmPath = require.resolve('vscode-oniguruma/release/onig.wasm');

// One representative construct per grammar rule.
const defaultSamples = [
  'import std::core;',
  'struct Point {',
  '    x: i32',
  '};',
  'impl Point {',
  '    fn sum(self: Point) -> i32 {',
  '        return self.x;',
  '    }',
  '    fn zero() -> Point {',
  '        return Point { };',
  '    }',
  '}',
  // "new" is a keyword, but also a common associated-function name: the
  // grammar must not highlight it as a keyword in `fn new(...)` or
  // `Type::new(...)`.
  '// @scopes entity.name.function',
  'fn new(x: i32) -> Point {',
  '// @scopes entity.name.function.call',
  'return Point::new(x);',
  '// @scopes keyword.declaration entity.name.type',
  'let fresh: Point = new Point[1];',
  'let value: i32 = 42;',
  'let f: f64 = 1.5;',
  'std::println("hello");',
  'let result: std::result = std::ok(1);',
  'if value > 0 { return 1; }',
  'while value != 0 { break; }',
  'macro greet(name: str) { println("hi", name); }',
];

function parseSample(content) {
  const lines = content.split(/\r?\n/);
  const samples = [];
  let required = null;
  for (const line of lines) {
    const directive = line.match(/\/\/\s*@scopes\s+(.+)$/);
    if (directive) {
      required = directive[1]
        .split(/\s+/)
        .map((s) => s.trim())
        .filter((s) => s.length > 0);
      continue;
    }
    if (line.trim().length === 0) {
      continue;
    }
    samples.push({ line, required });
    required = null;
  }
  return samples;
}

async function main() {
  const raw = vt.parseRawGrammar(fs.readFileSync(grammarPath, 'utf8'), grammarPath);

  const wasmBin = fs.readFileSync(wasmPath).buffer;
  const onigLib = (async () => {
    await oniguruma.loadWASM(wasmBin);
    return {
      createOnigString: (s) => oniguruma.createOnigString(s),
      createOnigScanner: (patterns) => new oniguruma.OnigScanner(patterns),
    };
  })();

  const registry = new vt.Registry({
    loadGrammar: (scopeName) => Promise.resolve(scopeName === raw.scopeName ? raw : null),
    loadGrammarWithEmbeddedLanguages: (scopeName) =>
      Promise.resolve(scopeName === raw.scopeName ? raw : null),
    onigLib,
  });

  const grammar = await registry.loadGrammar(raw.scopeName);

  const sampleFiles = process.argv.length > 2 ? process.argv.slice(2) : null;

  let failures = 0;
  const files = sampleFiles ?? [];
  if (files.length === 0) {
    files.push({ name: '<default>', content: defaultSamples.join('\n') });
  }

  for (const file of files) {
    const content = typeof file === 'string' ? fs.readFileSync(file, 'utf8') : file.content;
    const name = typeof file === 'string' ? file : file.name;
    const samples = parseSample(content);
    let stack = vt.INITIAL;
    for (const { line, required } of samples) {
      const result = grammar.tokenizeLine(line, stack);
      stack = result.ruleStack;
      const scopes = result.tokens.map((t) => t.scopes[t.scopes.length - 1]);
      for (const requiredScope of required ?? []) {
        const matched = scopes.some((s) => s.startsWith(requiredScope));
        if (!matched) {
          failures++;
          console.error(
            `${name}: line did not produce scope ` +
              `'${requiredScope}':\n  ${line}\n  ` +
              `scopes: ${scopes.join(', ')}`,
          );
        }
      }
    }
  }

  if (failures > 0) {
    console.error(`\n${failures} grammar check failure(s).`);
    process.exit(1);
  }
  console.log('Grammar checks passed.');
}

main().catch((e) => {
  console.error(e);
  process.exit(1);
});
