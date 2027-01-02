// CoreGraphics.Region: indices, contours, subregions, data and polygons (tools/swift-diff.sh).
import CoreGraphics
import Foundation
setbuf(stdout, nil)
typealias A = CoreGraphics.Region
func R(_ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat) -> CGRect { return CGRect(x: x, y: y, width: w, height: h) }
func M(_ r: [CGRect]) -> A { return A(rects: r) }
func rs(_ r: A) -> [String] { return r.rects.map { "\($0.minX),\($0.minY),\($0.width),\($0.height)" } }
func pts(_ r: A, _ o: A.ContourOptions) -> String { return r.contour(options: o).map { "[" + $0.map { "(\($0.x),\($0.y))" }.joined() + "]" }.joined(separator: " ") }
func show(_ n: String, _ r: A) {
  print(n, rs(r), r.startIndex, r.endIndex, r.indices.count)
  for o in [A.ContourOptions([]), .excludeHoles, .includeCornerIntersections] {
    print(n, o.rawValue, pts(r, o)); print(n, o.rawValue, "sub", r.subregions(options: o).map { rs($0) })
  }
}
print("empty", A().startIndex, A().endIndex)
show("gap", M([R(0, 0, 2, 2), R(0, 5, 2, 2)]))
show("U", M([R(0, 0, 2, 10), R(8, 0, 2, 10), R(2, 0, 6, 2)]))
show("W", M([R(0, 5, 2, 5), R(8, 5, 2, 5), R(4, 5, 2, 5), R(0, 3, 10, 2)]))
show("tie", M([R(6, 0, 2, 4), R(0, 2, 2, 2), R(3, 1, 2, 3)]))
var h = A(R(0, 0, 20, 10)); h.subtract(R(12, 2, 4, 4)); h.subtract(R(2, 2, 4, 4)); show("twoholes", h)
var nest = A(R(0, 0, 20, 20)); nest.subtract(R(2, 2, 16, 16)); nest.formUnion(R(6, 6, 8, 8)); nest.subtract(R(8, 8, 4, 4)); show("nest", nest)
show("cornerhole", M([R(0, 0, 10, 2), R(0, 2, 2, 2), R(4, 2, 6, 2), R(0, 4, 4, 2), R(6, 4, 4, 2), R(0, 6, 10, 2)]))
show("checker", M([R(0, 0, 2, 2), R(2, 2, 2, 2), R(0, 4, 2, 2), R(4, 0, 2, 2)]))
for n in [1, 16, 31, 33, 40] { print("data", n, A(dataRepresentation: Data(repeating: 0, count: n)).map { rs($0) } as Any) }
func d(_ v: [Double]) -> Data { return v.withUnsafeBufferPointer { Data(buffer: $0) } }
print("data overlap", A(dataRepresentation: d([0, 4, 0, 4, 2, 6, 2, 6])).map { rs($0) } as Any)
print("data reversed", A(dataRepresentation: d([4, 0, 0, 4])).map { rs($0) } as Any)
print("data zero", A(dataRepresentation: d([0, 0, 0, 4])).map { rs($0) } as Any)
print("data unsorted", A(dataRepresentation: d([0, 1, 5, 6, 0, 1, 0, 1])).map { rs($0) } as Any)
for j in ["[{\"x\":[0,4],\"y\":[0,4]},{\"x\":[2,6],\"y\":[2,6]}]", "[]", "{}", "\"AA==\""] {
  do { print("dec", rs(try JSONDecoder().decode(A.self, from: Data(j.utf8)))) } catch { print("dec error", error) }
}
print("pt", A(R(0, 0, 4, 4)).contains(CGPoint(x: 4, y: 4)), A(R(0, 0, 4, 4)).contains(CGPoint(x: 0, y: 4)))
print("poly dup", rs(A(filling: [[CGPoint(x: 0, y: 0), CGPoint(x: 5, y: 0), CGPoint(x: 5, y: 0), CGPoint(x: 10, y: 0), CGPoint(x: 10, y: 10), CGPoint(x: 0, y: 10)]], rule: .winding)))
print("poly mixed", rs(A(filling: [[CGPoint(x: 0, y: 0), CGPoint(x: 4, y: 0), CGPoint(x: 4, y: 4), CGPoint(x: 0, y: 4)], [CGPoint(x: 10, y: 0), CGPoint(x: 14, y: 0), CGPoint(x: 10, y: 4)]], rule: .winding)))
print("poly opp", rs(A(filling: [[CGPoint(x: 0, y: 0), CGPoint(x: 10, y: 0), CGPoint(x: 10, y: 10), CGPoint(x: 0, y: 10)], [CGPoint(x: 2, y: 2), CGPoint(x: 2, y: 8), CGPoint(x: 8, y: 8), CGPoint(x: 8, y: 2)]], rule: .winding)))
let cp = CGMutablePath(); cp.move(to: .zero); cp.addCurve(to: CGPoint(x: 10, y: 0), control1: CGPoint(x: 3, y: 0), control2: CGPoint(x: 6, y: 0)); cp.addLine(to: CGPoint(x: 10, y: 10)); cp.addLine(to: CGPoint(x: 0, y: 10))
print("path straightcurve", rs(A(filling: cp, rule: .winding)))
print("area", A(R(0, 0, 3, 4)).area, A(R(0, 0, 3, 4)).isRect)
