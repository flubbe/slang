// test/lsp/fixtures/hover_macro.sl
//
// Fixture for macro hover tests: invokes the std::format! macro and
// declares a variable after the macro call. Line positions (0-based):
//   4  `std::println(std::format!("value: {}", 42));`
//   6  `let cur_bytes: i32 = 7;`
//   7  `return cur_bytes;`
import std;

fn main(args: str[]) -> i32 {
    std::println(std::format!("value: {}", 42));

    let cur_bytes: i32 = 7;
    return cur_bytes;
}
