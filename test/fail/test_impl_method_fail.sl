import std;

struct Point {
    x: i32
};

impl Point {
    fn sum(self: Point) -> i32 {
        return self.x;
    }
}

fn main(args: str[]) -> i32 {
    let p: Point = Point {
        x: 1
    };
    std::println(std::format!("{}", p.missing()));
    return 0;
}
