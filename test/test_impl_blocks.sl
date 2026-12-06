import std;

struct Point {
    x: i32,
    y: i32
};

struct Vec2 {
    x: i32,
    y: i32
};

impl Point {
    fn new(x: i32, y: i32) -> Point {
        return Point {
            x: x,
            y: y
        };
    }

    fn sum(self: Point) -> i32 {
        return self.x + self.y;
    }

    fn scale(self: Point, factor: i32) -> Point {
        return Point::new(self.x * factor, self.y * factor);
    }
}

impl Vec2 {
    // NOTE Same method name as Point::sum.
    fn sum(self: Vec2) -> i32 {
        return self.x + self.y;
    }
}

impl Point {
    // NOTE Multiple impl blocks for the same type.
    fn product(self: Point) -> i32 {
        return self.x * self.y;
    }
}

fn make_point(x: i32, y: i32) -> Point {
    return Point::new(x, y);
}

fn main(args: str[]) -> i32 {
    let p: Point = Point::new(1, 2);

    std::assert(p.sum() == 3, "p.sum() == 3");

    // Method call with arguments.
    let q: Point = p.scale(3);
    std::assert(q.sum() == 9, "q.sum() == 9");

    // Qualified associated-function call.
    std::assert(Point::new(3, 4).sum() == 7, "Point::new(3, 4).sum() == 7");

    // Method call on a function result.
    let r: Point = make_point(5, 5);
    std::assert(r.sum() == 10, "r.sum() == 10");

    // Method from a second impl block.
    std::assert(p.product() == 2, "p.product() == 2");

    // Same method name on a different type.
    let v: Vec2 = Vec2 {
        x: 10,
        y: 20
    };
    std::assert(v.sum() == 30, "v.sum() == 30");

    // Receiver forms.
    std::assert((p).sum() == 3, "(p).sum() == 3");

    let arr: Point[] = new Point[2];
    arr[0] = Point {
        x: 1,
        y: 2
    };
    std::assert(arr[0].sum() == 3, "arr[0].sum() == 3");

    std::println("impl blocks: OK");

    return 0;
}
