import std;

struct Point {
    x: i32
};

struct Other {
    x: i32
};

impl Point {
    fn sum(self: Point) -> i32 {
        return self.x;
    }
}

fn main(args: str[]) -> i32 {
    let o: Other = Other {
        x: 1
    };
    std::println(std::format!("{}", o.sum()));
    return 0;
}
