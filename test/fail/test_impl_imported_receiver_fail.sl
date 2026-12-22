import std;
import test_structs;

// The test_structs module does not export a type with a bare name that
// collides with a local one; its struct L is referenced qualified.
struct L {
    data: str
};

impl L {
    fn grab(self: L) -> str {
        return self.data;
    }
}

fn main(args: str[]) -> i32 {
    let s: test_structs::L = test_structs::L {
        data: "root",
        next: null
    };
    std::println(std::format!("{}", s.grab()));
    return 0;
}
