import std;

struct R {
    i: i32
};

struct S {
    arr: i32[]
};

struct Si16 {
    arr: i16[]
};

struct T {
    s: S
};

fn foo() -> i32 {
    return -1;
}

fn test_nested_evaluation0() -> void {
    std::println("nested evaluations: objects");

    {
        let obj: R = R {
            i: 2
        };

        let y: i32 = obj.i++;

        std::println(std::format!("obj.i = {} / y = {}", obj.i, y));

        std::assert(obj.i == 3, "obj.i == 3");
        std::assert(y == 2, "y == 2");
    }
    {
        let obj: R = R {
            i: 2
        };

        let y: i32 = obj.i--;

        std::println(std::format!("obj.i = {} / y = {}", obj.i, y));

        std::assert(obj.i == 1, "obj.i == 1");
        std::assert(y == 2, "y == 2");
    }
}

fn test_nested_evaluation1() -> void {
    std::println("nested evaluations: objects / arrays 1");

    {
        let obj: S = S {
            arr: [1, 2, 3]
        };
        let i: i32 = 1;

        obj.arr[i++] += foo();

        std::println(std::format!("i = {} / obj.arr=[{}, {}, {}] / obj.arr.length = {},", i, obj.arr[0], obj.arr[1], obj.arr[2], obj.arr.length));

        std::assert(obj.arr[0] == 1, "obj.arr[0] == 1");
        std::assert(obj.arr[1] == 1, "obj.arr[1] == 1");
        std::assert(obj.arr[2] == 3, "obj.arr[2] == 3");
        std::assert(i == 2, "i == 2");
    }
    {
        let obj: S = S {
            arr: [1, 2, 3]
        };
        let i: i32 = 1;

        obj.arr[i--] -= foo();

        std::println(std::format!("i = {} / obj.arr=[{}, {}, {}] / obj.arr.length = {},", i, obj.arr[0], obj.arr[1], obj.arr[2], obj.arr.length));

        std::assert(obj.arr[0] == 1, "obj.arr[0] == 1");
        std::assert(obj.arr[1] == 3, "obj.arr[1] == 3");
        std::assert(obj.arr[2] == 3, "obj.arr[2] == 3");
        std::assert(i == 0, "i == 0");
    }
}

fn test_nested_evaluation1_i16() -> void {
    std::println("nested evaluations: objects / arrays 1 (i16)");

    {
        let obj: Si16 = Si16 {
            arr: [1i16, 2i16, 3i16]
        };
        let i: i32 = 1;

        obj.arr[i++] += foo() as i16;

        std::println(std::format!("i = {} / obj.arr=[{}, {}, {}] / obj.arr.length = {},", i, obj.arr[0], obj.arr[1], obj.arr[2], obj.arr.length));

        std::assert(obj.arr[0] == 1i16, "obj.arr[0] == 1");
        std::assert(obj.arr[1] == 1i16, "obj.arr[1] == 1");
        std::assert(obj.arr[2] == 3i16, "obj.arr[2] == 3");
        std::assert(i == 2, "i == 2");
    }
    {
        let obj: Si16 = Si16 {
            arr: [1i16, 2i16, 3i16]
        };
        let i: i32 = 1;

        obj.arr[i--] -= foo() as i16;

        std::println(std::format!("i = {} / obj.arr=[{}, {}, {}] / obj.arr.length = {},", i, obj.arr[0], obj.arr[1], obj.arr[2], obj.arr.length));

        std::assert(obj.arr[0] == 1i16, "obj.arr[0] == 1");
        std::assert(obj.arr[1] == 3i16, "obj.arr[1] == 3");
        std::assert(obj.arr[2] == 3i16, "obj.arr[2] == 3");
        std::assert(i == 0, "i == 0");
    }
}

fn test_nested_evaluation2() -> void {
    std::println("nested evaluations: objects / arrays 2");

    {
        let obj2: T = T {
            s: S {
                arr: [1, 2, 3]
            }
        };
        let i: i32 = 2;

        obj2.s.arr[i++] += foo();

        std::println(std::format!("i = {} / obj2.s.arr=[{}, {}, {}] / obj2.s.arr.length = {},", i, obj2.s.arr[0], obj2.s.arr[1], obj2.s.arr[2], obj2.s.arr.length));

        std::assert(obj2.s.arr[0] == 1, "obj2.s.arr[0] == 1");
        std::assert(obj2.s.arr[1] == 2, "obj2.s.arr[1] == 2");
        std::assert(obj2.s.arr[2] == 2, "obj2.s.arr[2] == 2");
        std::assert(i == 3, "i == 3");
    }
    {
        let obj2: T = T {
            s: S {
                arr: [1, 2, 3]
            }
        };
        let i: i32 = 2;

        obj2.s.arr[i--] -= foo();

        std::println(std::format!("i = {} / obj2.s.arr=[{}, {}, {}] / obj2.s.arr.length = {},", i, obj2.s.arr[0], obj2.s.arr[1], obj2.s.arr[2], obj2.s.arr.length));

        std::assert(obj2.s.arr[0] == 1, "obj2.s.arr[0] == 1");
        std::assert(obj2.s.arr[1] == 2, "obj2.s.arr[1] == 2");
        std::assert(obj2.s.arr[2] == 4, "obj2.s.arr[2] == 4");
        std::assert(i == 1, "i == 1");
    }
}

fn test_nested_evaluation3() -> void {
    std::println("nested evaluations: arrays");

    {
        let y: i32;
        let a: i32[] = [1, 2, 3];
        let i: i32 = 0;

        y = a[i]++;

        std::println(std::format!("i = {} / y = {} / a = [{}, {}, {}]", i, y, a[0], a[1], a[2]));

        std::assert(a[0] == 2, "a[0] == 2");
        std::assert(a[1] == 2, "a[1] == 2");
        std::assert(a[2] == 3, "a[2] == 3");
        std::assert(y == 1, "y == 1");
        std::assert(i == 0, "i == 0");

        let z: i32;
        z = ++a[i];

        std::println(std::format!("i = {} / z = {} / a = [{}, {}, {}]", i, z, a[0], a[1], a[2]));

        std::assert(a[0] == 3, "a[0] == 3");
        std::assert(a[1] == 2, "a[1] == 2");
        std::assert(a[2] == 3, "a[2] == 3");
        std::assert(z == 3, "z == 3");
        std::assert(i == 0, "i == 0");
    }
    {
        let y: i32;
        let a: i32[] = [1, 2, 3];
        let i: i32 = 0;

        y = a[i]--;

        std::println(std::format!("i = {} / y = {} / a = [{}, {}, {}]", i, y, a[0], a[1], a[2]));

        std::assert(a[0] == 0, "a[0] == 0");
        std::assert(a[1] == 2, "a[1] == 2");
        std::assert(a[2] == 3, "a[2] == 3");
        std::assert(y == 1, "y == 1");
        std::assert(i == 0, "i == 0");

        let z: i32;
        z = --a[i];

        std::println(std::format!("i = {} / z = {} / a = [{}, {}, {}]", i, z, a[0], a[1], a[2]));

        std::assert(a[0] == -1, "a[0] == -1");
        std::assert(a[1] == 2, "a[1] == 2");
        std::assert(a[2] == 3, "a[2] == 3");
        std::assert(z == -1, "z == -1");
        std::assert(i == 0, "i == 0");
    }
}

fn test_nested_evaluation3_i8() -> void {
    std::println("nested evaluations: arrays (i8)");

    {
        let y: i8;
        let a: i8[] = [1i8, 2i8, 3i8];
        let i: i32 = 0;

        y = a[i]++;

        std::println(std::format!("i = {} / y = {} / a = [{}, {}, {}]", i, y, a[0], a[1], a[2]));

        std::assert(a[0] == 2i8, "a[0] == 2");
        std::assert(a[1] == 2i8, "a[1] == 2");
        std::assert(a[2] == 3i8, "a[2] == 3");
        std::assert(y == 1i8, "y == 1");
        std::assert(i == 0, "i == 0");

        let z: i8;
        z = ++a[i];

        std::println(std::format!("i = {} / z = {} / a = [{}, {}, {}]", i, z, a[0], a[1], a[2]));

        std::assert(a[0] == 3i8, "a[0] == 3");
        std::assert(a[1] == 2i8, "a[1] == 2");
        std::assert(a[2] == 3i8, "a[2] == 3");
        std::assert(z == 3i8, "z == 3");
        std::assert(i == 0, "i == 0");
    }
    {
        let y: i8;
        let a: i8[] = [1i8, 2i8, 3i8];
        let i: i32 = 0;

        y = a[i]--;

        std::println(std::format!("i = {} / y = {} / a = [{}, {}, {}]", i, y, a[0], a[1], a[2]));

        std::assert(a[0] == 0i8, "a[0] == 0");
        std::assert(a[1] == 2i8, "a[1] == 2");
        std::assert(a[2] == 3i8, "a[2] == 3");
        std::assert(y == 1i8, "y == 1");
        std::assert(i == 0, "i == 0");

        let z: i8;
        z = --a[i];

        std::println(std::format!("i = {} / z = {} / a = [{}, {}, {}]", i, z, a[0], a[1], a[2]));

        std::assert(a[0] == -1i8, "a[0] == -1");
        std::assert(a[1] == 2i8, "a[1] == 2");
        std::assert(a[2] == 3i8, "a[2] == 3");
        std::assert(z == -1i8, "z == -1");
        std::assert(i == 0, "i == 0");
    }
}

fn test_chained_assignments() -> void {
    let x: i32;
    let y: i32;
    let z: i32;

    x = y = 3;
    std::assert(x == 3, "x == 3");
    std::assert(y == 3, "y == 3");

    z = x = y = 4;
    std::assert(x == 4, "x == 4");
    std::assert(y == 4, "y == 4");
    std::assert(z == 4, "z == 4");
}

fn test_compound_assignments() -> void {
    let x: i32 = 1;
    x += 2;

    std::assert(x == 3, "x == 3");

    let a: i32[] = [0];
    let y: i32;

    a[0] = 1;
    y = a[0] += 2;

    std::assert(a[0] == 3, "a[0] == 3");
    std::assert(y == 3, "y == 3");
}

fn return_modified_input_i32(a: i32[]) -> i32[] {
    a[1] += -1;
    return a;
}

fn return_modified_input_i8(a: i8[]) -> i8[] {
    a[1] += -1i8;
    return a;
}

fn generate_array_i32() -> i32[] {
    return new i32[3];
}

fn test_modify_returned_array() -> void {
    std::println("modify returned array: i8");

    let a: i8[] = [1i8, 2i8, 3i8];
    return_modified_input_i8(a)[0] -= 1i8;

    std::println(std::format!("{} {} {}", a[0], a[1], a[2]));

    std::assert(a[0] == 0i8, "a[0] == 0");
    std::assert(a[1] == 1i8, "a[1] == 1");
    std::assert(a[2] == 3i8, "a[2] == 3");

    std::println("modify returned array: i32");

    let b: i32[] = [1, 2, 3];
    return_modified_input_i32(b)[0] += 1;

    std::println(std::format!("{} {} {}", b[0], b[1], b[2]));

    std::assert(b[0] == 2, "b[0] == 2");
    std::assert(b[1] == 1, "b[1] == 1");
    std::assert(b[2] == 3, "b[2] == 3");

    // GC test for return values.
    generate_array_i32()[0] = 13;
}

const ABS: f32 = 1e-6 as f32;

fn approx_eq(value: f32, expected: f32, message: str) -> void {
    std::assert(std::abs(value - expected) < ABS, message);
}

fn test_negation() -> void {
    let i0: i8 = -1i8;
    let i1: i16 = -2i16;
    let i2: i32 = -3i32;
    let i3: i64 = -4i64;
    let f: f32 = -5.0f32;
    let d: f64 = -6.0f64;

    std::assert(i0 + 1i8 == 0i8, "i0 + 1 == 0");
    std::assert(i1 + 2i16 == 0i16, "i1 + 2 == 0");
    std::assert(i2 + 3i32 == 0i32, "i2 + 3 == 0");
    std::assert(i3 + 4i64 == 0i64, "i3 + 4 == 0");

    approx_eq(f + 5.0f32, 0.0f32, "f + 5 == 0");
    approx_eq((d + 6.0f64) as f32, 0.0f32, "d + 6 == 0");
}

fn test_parenthesized_member_access() -> void {
    let obj: R = R {
        i: 2
    };
    let other: R = R {
        i: 0
    };

    // Member access and assignment on parenthesized left-hand sides.
    std::assert((obj).i == 2, "(obj).i == 2");
    std::assert(((obj)).i == 2, "((obj)).i == 2");

    (other).i = 13;
    ((obj)).i = 42;

    std::assert((other).i == 13, "(other).i == 13");
    std::assert(((obj)).i == 42, "((obj)).i == 42");

    // Member access on a parenthesized LHS within conditions. Where the
    // member access ends the condition, the '{' of the block directly
    // follows the member name: the parser must not mistake it for a
    // struct initializer of the member.
    let count: i32 = 0;
    if(obj).i != 0 {
        count = 1;
    }
    std::assert(count == 1, "count == 1");

    if(obj).i {
        count += 1;
    }
    std::assert(count == 2, "count == 2");

    while(obj).i {
        ((obj)).i -= 1;
        count += 1;
    }
    std::assert(((obj)).i == 0, "((obj)).i == 0");
    std::assert(count == 44, "count == 44");
}

fn test_postfix_chain_association() -> void {
    let obj: S = S {
        arr: [10, 20, 30]
    };
    let zero: R = R {
        i: 0
    };
    let nonzero: R = R {
        i: 2
    };

    // Subscripts chain onto parenthesised access chains: `(obj).arr[i]`
    // parses like `obj.arr[i]`.
    std::assert((obj).arr[0] == 10, "(obj).arr[0] == 10");
    (obj).arr[1] = 42;
    std::assert(obj.arr[1] == 42, "(obj).arr[1] = 42");

    // Chains continue after a subscript.
    std::assert((obj).arr[0] + obj.arr[1] == 52, "chain after subscript");

    // Postfix operators on parenthesised chains.
    let r: R = R {
        i: 5
    };
    let y: i32 = (r).i++;
    std::assert(y == 5, "(r).i++ returns the old value");
    std::assert(r.i == 6, "(r).i++ increments");

    // Field access binds tighter than unary `!`: `!((r)).i` parses as
    // `!((r).i)`, exactly like `!r.i`.
    std::assert(!zero.i == 1, "!zero.i == 1");
    std::assert(!((zero)).i == 1, "!((zero)).i == 1");
    std::assert(!nonzero.i == 0, "!nonzero.i == 0");
    std::assert(!((nonzero)).i == 0, "!((nonzero)).i == 0");

    // Parenthesised subscript chains inside conditions.
    let count: i32 = 0;
    if(obj).arr[0] > 0 {
        count = 1;
    }
    std::assert(count == 1, "condition with parenthesised subscript chain");
}

fn main(args: str[]) -> i32 {
    test_nested_evaluation0();
    test_nested_evaluation1();
    test_nested_evaluation2();
    test_nested_evaluation3();

    test_nested_evaluation1_i16();
    test_nested_evaluation3_i8();

    test_chained_assignments();
    test_compound_assignments();

    test_modify_returned_array();

    test_negation();

    test_parenthesized_member_access();

    test_postfix_chain_association();

    return 0;
}
