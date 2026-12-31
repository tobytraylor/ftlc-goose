import std;
struct Item { id: i64, value: i64 }
fn total(items: const Item[:]) -> i64 {
    var result: i64 = 0;
    for item in items { result += item.value; }
    return result;
}
fn main() {
    var items: Item[>..] = [];
    for i: i64 in 1..6 { items.push(Item { i, i * i }); }
    print("total=", total(items), " first=", items[0].id, " count=", items.len);
}
