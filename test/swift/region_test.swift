// CoreGraphics.Region: the same program runs against Apple's library and ours (tools/swift-diff.sh).
import CoreGraphics
import Foundation
setbuf(stdout, nil)
typealias A = CoreGraphics.Region
func hex(_ d: Data) -> String { return d.map { String(format: "%02x", $0) }.joined() }
func p(_ n: String, _ r: A) { print(n, r.rects.map { "\($0.minX),\($0.minY),\($0.width),\($0.height)" }, r.isEmpty, r.isRectOnly, r.isInfinite, r.boundsRect) }
func pd(_ n: String, _ r: A) { p(n, r); print(n, "data", r.dataRepresentation.count, hex(r.dataRepresentation)) }
func R(_ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat) -> CGRect { return CGRect(x: x, y: y, width: w, height: h) }
let one = A(R(1, 2, 3, 4))
pd("one", one); pd("empty", A()); pd("null", A(CGRect.null)); pd("inf", .infinite); pd("zero", A(R(5, 5, 0, 3))); pd("neg", A(R(5, 5, -3, -2)))
var t = A(R(0, 0, 2, 2)); t.formUnion(R(4, 0, 2, 2)); pd("pair", t)
t.formUnion(R(0, 2, 2, 2)); pd("three", t)
var g = A(R(0, 0, 2, 2)); g.formUnion(R(0, 5, 2, 2)); pd("gap", g)
var fromNull = A(); fromNull.formUnion(R(0, 0, 1, 1)); p("fromNull", fromNull)
p("nan", A(R(.nan, 0, 1, 1)))
p("fromcg", A(cgRegion: A(R(0.3, 0.3, 2.2, 2.2)).cgRegion))
// polygons
func poly(_ n: String, _ pts: [[(CGFloat, CGFloat)]], _ rule: CGPathFillRule = .winding) {
  p(n, A(filling: pts.map { $0.map { CGPoint(x: $0.0, y: $0.1) } }, rule: rule))
}
poly("square", [[(0, 0), (10, 0), (10, 10), (0, 10)]])
poly("squarecw", [[(0, 0), (0, 10), (10, 10), (10, 0)]])
poly("ell", [[(0, 0), (10, 0), (10, 5), (5, 5), (5, 10), (0, 10)]])
poly("two", [[(0, 0), (10, 0), (10, 10), (0, 10)], [(2, 2), (8, 2), (8, 8), (2, 8)]])
poly("twoeo", [[(0, 0), (10, 0), (10, 10), (0, 10)], [(2, 2), (8, 2), (8, 8), (2, 8)]], .evenOdd)
poly("tri", [[(0, 0), (10, 0), (0, 10)]])
poly("trap", [[(0, 0), (10, 0), (8, 10), (2, 10)]])
poly("frac", [[(0.5, 0.5), (10.5, 0.5), (10.5, 10.5), (0.5, 10.5)]])
poly("line", [[(0, 0), (10, 0)]])
poly("open3", [[(0, 0), (10, 0), (10, 10)]])
p("pathrect", A(filling: CGPath(rect: R(1, 1, 5, 5), transform: nil), rule: .winding))
p("pathround", A(filling: CGPath(roundedRect: R(0, 0, 20, 20), cornerWidth: 4, cornerHeight: 4, transform: nil), rule: .winding))
// inset
var el = A(R(0, 0, 10, 10)); el.formUnion(R(10, 0, 5, 4))
p("el", el); p("el.in1", el.insetBy(dx: 1, dy: 1)); p("el.out1", el.insetBy(dx: -1, dy: -1)); p("el.mix", el.insetBy(dx: 1, dy: -1))
p("one.inbig", one.insetBy(dx: 5, dy: 5)); p("inf.in", A.infinite.insetBy(dx: 1, dy: 1))
var h = A(R(0, 0, 10, 10)); h.subtract(R(4, 4, 2, 2)); p("hole.out2", h.insetBy(dx: -2, dy: -2)); p("hole.in1", h.insetBy(dx: 1, dy: 1))
// operations
for rule in [FloatingPointRoundingRule.down, .up, .towardZero, .awayFromZero, .toNearestOrAwayFromZero, .toNearestOrEven] {
  var r = A(R(-1.5, 0.3, 4, 2.2)); r.apply([.round(rule, 1)]); p("round \(rule)", r)
}
var s2 = A(R(0.3, 0.3, 2.2, 2.2)); s2.apply([.round(.down, 2)]); p("round down 2", s2)
var tr = A(R(1, 1, 2, 2)); tr.apply([.transform(2, 3, 5, 7)]); p("op.transform 2 3 5 7", tr)
var tr2 = A(R(1, 1, 2, 2)); tr2.apply(CGAffineTransform(scaleX: -1, y: 1)); p("flip", tr2)
var rot = el; rot.apply(CGAffineTransform(a: 0, b: 1, c: -1, d: 0, tx: 0, ty: 0)); p("rot90", rot)
var sh = el; sh.apply(CGAffineTransform(a: 1, b: 0, c: 0.5, d: 1, tx: 0, ty: 0)); p("shear", sh)
var inf = A.infinite; inf.apply(CGAffineTransform(translationX: 5, y: 5)); p("inf.moved", inf)
// contours and subregions
func pts(_ r: A, _ o: A.ContourOptions) -> String { return r.contour(options: o).map { "[" + $0.map { "(\($0.x),\($0.y))" }.joined() + "]" }.joined(separator: " ") }
for (n, r) in [("one", one), ("el", el), ("hole", h), ("gap", g), ("pair", t)] {
  for o in [0, 1, 2, 3] {
    print("contour", n, o, pts(r, A.ContourOptions(rawValue: o)))
    print("sub", n, o, r.subregions(options: A.ContourOptions(rawValue: o)).map { $0.rects.map { "\($0.minX),\($0.minY),\($0.width),\($0.height)" } })
  }
}
var nest = A(R(0, 0, 20, 20)); nest.subtract(R(2, 2, 16, 16)); nest.formUnion(R(6, 6, 8, 8)); nest.subtract(R(8, 8, 4, 4))
for o in [0, 1] { print("contour nest", o, pts(nest, A.ContourOptions(rawValue: o))); print("sub nest", o, nest.subregions(options: A.ContourOptions(rawValue: o)).map { $0.rects.map { "\($0.minX),\($0.minY),\($0.width),\($0.height)" } }) }
print("contour empty", pts(A(), []), A().contourPath(options: []).isEmpty)
print("desc", A(), A.infinite.debugDescription)
print("mirror", Mirror(reflecting: t).displayStyle as Any, Mirror(reflecting: t).children.map { "\($0.label ?? "-")=\($0.value)" })
print("mirror e", Mirror(reflecting: A()).children.count)
print("idx", t.startIndex, t.endIndex, t.index(after: t.startIndex))
let e = JSONEncoder(); e.outputFormatting = .sortedKeys
for r in [A(), t] { print("json", String(data: try! e.encode(r), encoding: .utf8)!) }
print("hash", one.hashValue == A(R(1, 2, 3, 4)).hashValue, A() == A(CGRect.null))
var set = A(R(0, 0, 4, 4)); let ins = set.insert((x: 2 ..< 6, y: 0 ..< 4)); print("insert", ins.inserted, ins.memberAfterInsert); p("ins", set)
print("insert again", set.insert((x: 1 ..< 2, y: 1 ..< 2)))
print("remove", set.remove((x: 5 ..< 9, y: 0 ..< 1)) as Any); p("rem", set)
print("update", set.update(with: (x: 0 ..< 9, y: 0 ..< 1)) as Any); p("upd", set)
print("update2", set.update(with: (x: 20 ..< 21, y: 0 ..< 1)) as Any)
print("contains touch", one.contains(CGPoint(x: 1, y: 2)), one.contains(CGPoint(x: 4, y: 3)), one.contains(R(1, 2, 3, 4)), one.contains(CGRect.zero), one.contains(R(2, 3, 0, 1)), A().isSuperset(of: A()), A().isDisjoint(with: A()))
