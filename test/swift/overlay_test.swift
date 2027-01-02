// The Swift part of CoreGraphics, printed.  Built against our module (which has the names Apple does not publish) and
// run with Apple's library and with ours: the two outputs are compared.  BSD-2-Clause.
import CoreGraphics
import Foundation
setbuf(stdout, nil)

func show(_ name: String, _ value: Any) { print(name, value) }

func json<T: Codable>(_ name: String, _ value: T) {
  do {
    let encoder = JSONEncoder()
    encoder.outputFormatting = .sortedKeys
    let data = try encoder.encode(value)
    let text = String(decoding: data, as: UTF8.self)
    print(name, text, try JSONDecoder().decode(T.self, from: data))
  } catch {
    print(name, "error", error)
  }
}

func path(_ p: CGPath) -> String {
  var out = ""
  p.applyWithBlock { e in
    let n = [CGPathElementType.moveToPoint: 1, .addLineToPoint: 1, .addQuadCurveToPoint: 2, .addCurveToPoint: 3,
             .closeSubpath: 0][e.pointee.type] ?? 0
    out += "[\(e.pointee.type.rawValue)"
    for i in 0 ..< n { out += String(format: " %.4f,%.4f", e.pointee.points[i].x, e.pointee.points[i].y) }
    out += "]"
  }
  return out
}

// values
let p = CGPoint(x: 1.5, y: -2), s = CGSize(width: 3, height: 4), v = CGVector(dx: 5, dy: 6)
let r = CGRect(x: 10, y: 20, width: -5, height: 8), t = CGAffineTransform(a: 1, b: 2, c: 3, d: 4, tx: 5, ty: 6)
for (name, value) in [("point", p as Any), ("size", s), ("vector", v), ("rect", r), ("transform", t)] {
  print(name, value, String(reflecting: value), Mirror(reflecting: value).children.map { "\($0.label ?? "-")=\($0.value)" })
}
json("json.point", p); json("json.size", s); json("json.vector", v); json("json.rect", r); json("json.transform", t)
show("eq", [p == CGPoint(x: 1.5, y: -2), s == .zero, v == .zero, r == r.standardized, t == .identity])
// Hasher is seeded for every process: equal values must give equal hashes, not a fixed number
show("hash", [p.hashValue == CGPoint(x: 1.5, y: -2).hashValue, r.hashValue == r.standardized.hashValue,
              t.hashValue == t.hashValue, Set([s, s, .zero]).count == 2])
show("dict.point", CGPoint(dictionaryRepresentation: p.dictionaryRepresentation) as Any)
show("dict.size", CGSize(dictionaryRepresentation: s.dictionaryRepresentation) as Any)
show("dict.rect", CGRect(dictionaryRepresentation: r.dictionaryRepresentation) as Any)
show("dict.bad", [CGRect(dictionaryRepresentation: [:] as CFDictionary) == nil,
                  CGPoint(dictionaryRepresentation: ["X": 1] as CFDictionary) == nil])
let d = r.divided(atDistance: 2, from: .minXEdge)
show("divided", "\(d.slice) \(d.remainder)")

show("tolerance", [Double.defaultTolerance, Float.defaultTolerance])
// nearly equal: the C names are only reachable through the symbol table
func c<T>(_ name: String, _ type: T.Type) -> T {
  return unsafeBitCast(dlsym(UnsafeMutableRawPointer(bitPattern: -2), name)!, to: T.self)
}
typealias F2 = @convention(c) (CGFloat, CGFloat) -> Bool
typealias F3 = @convention(c) (CGFloat, CGFloat, CGFloat) -> Bool
typealias P2 = @convention(c) (CGPoint, CGPoint) -> Bool
typealias P3 = @convention(c) (CGPoint, CGPoint, CGFloat) -> Bool
typealias S2 = @convention(c) (CGSize, CGSize) -> Bool
typealias S3 = @convention(c) (CGSize, CGSize, CGFloat) -> Bool
typealias R2 = @convention(c) (CGRect, CGRect) -> Bool
typealias R3 = @convention(c) (CGRect, CGRect, CGFloat) -> Bool
typealias V2 = @convention(c) (CGVector, CGVector) -> Bool
typealias V3 = @convention(c) (CGVector, CGVector, CGFloat) -> Bool
let near2 = c("CGFloatNearlyEqualToFloat", F2.self), near3 = c("CGFloatNearlyEqualToFloatWithTolerance", F3.self)
let steps: [CGFloat] = [0, 1e-16, 1e-15, 1e-12, 1e-10, 1e-8, 1e-7, 1e-6, 1e-5, 2e-5, 1e-4, 1e-3]
for x: CGFloat in [0, 1, 1000, 1e9] {
  for delta in steps {
    let y = x + delta
    print("near", x, delta, near2(x, y), x.isNearlyEqual(to: y, tolerance: delta),
          x.isNearlyEqual(to: y, tolerance: delta / 2), near3(x, y, 1e-6))
  }
}
let inf = CGFloat.infinity, nan = CGFloat.nan
show("near.special", [near2(inf, inf), near2(inf, -inf), near2(nan, nan), inf.isNearlyEqual(to: inf, tolerance: 0),
                      CGFloat(1).isNearlyEqual(to: 2, tolerance: -1), CGFloat(1).isNearlyEqual(to: 1, tolerance: -1)])
show("near.types", [c("CGPointNearlyEqualToPoint", P2.self)(p, p), c("CGSizeNearlyEqualToSize", S2.self)(s, .zero),
                    c("CGRectNearlyEqualToRect", R2.self)(r, r.standardized), c("CGVectorNearlyEqualToVector", V2.self)(v, v),
                    c("CGPointNearlyEqualToPointWithTolerance", P3.self)(p, .zero, 2),
                    c("CGSizeNearlyEqualToSizeWithTolerance", S3.self)(s, .zero, 4),
                    c("CGRectNearlyEqualToRectWithTolerance", R3.self)(r, r.standardized, 5),
                    c("CGVectorNearlyEqualToVectorWithTolerance", V3.self)(v, .zero, 5),
                    r.isNearlyEqual(to: r.standardized, tolerance: 0), p.isNearlyEqual(to: .zero, tolerance: 2),
                    s.isNearlyEqual(to: .zero, tolerance: 3), v.isNearlyEqual(to: .zero, tolerance: 6)])
func bounded(_ e: some FloatRangeExpression) -> String { let b = e.bounded; return "\(b.lowerBound) \(b.upperBound)" }
show("range", bounded(CGFloat(1) ..< 2))
show("range.from", bounded(CGFloat(1)...))
show("range.upto", bounded(..<CGFloat(2)))

// bitmap information
show("alpha.all", CGImageAlphaInfo.allCases)
show("component.all", CGImageComponentInfo.allCases)
show("order.all", CGImageByteOrderInfo.allCases)
show("format.all", CGImagePixelFormatInfo.allCases)
for raw: UInt32 in [0, 1, 0x2002, 0x1105, 0x30006] {
  let info = CGBitmapInfo(rawValue: raw)
  print("bitmap", raw, info, String(reflecting: info),
        Mirror(reflecting: info).children.map { "\($0.label ?? "-")=\($0.value)" })
}

// colours and spaces
let red = CGColor(red: 1, green: 0, blue: 0, alpha: 0.5)
show("components", red.components as Any)
show("constant", [CGColor.white.components!, CGColor.black.components!, CGColor.clear.components!])
let literal: CGColor = #colorLiteral(red: 0.25, green: 0.5, blue: 0.75, alpha: 1)
show("literal", literal.components as Any)
let indexed = CGColorSpace(indexedBaseSpace: CGColorSpaceCreateDeviceRGB(), last: 1, colorTable: [1, 2, 3, 4, 5, 6])!
show("table", indexed.colorTable as Any)
show("table.none", CGColorSpaceCreateDeviceRGB().colorTable as Any)

// contexts
func draw(_ body: (CGContext) -> Void) -> String {
  let c = CGContext(data: nil, width: 8, height: 8, bitsPerComponent: 8, bytesPerRow: 32, space: CGColorSpaceCreateDeviceRGB(),
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  c.setShouldAntialias(false)
  body(c)
  let data = c.data!.bindMemory(to: UInt8.self, capacity: 256)
  return (0 ..< 8).map { y in (0 ..< 8).map { x in data[y * 32 + x * 4 + 3] > 127 ? "#" : "." }.joined() }.joined(separator: "/")
}
let square = [CGPoint(x: 1, y: 1), CGPoint(x: 7, y: 1), CGPoint(x: 7, y: 7), CGPoint(x: 1, y: 7)]
let inner = [CGRect(x: 1, y: 1, width: 6, height: 6), CGRect(x: 3, y: 3, width: 2, height: 2)]
for rule in [CGPathFillRule.winding, .evenOdd] {
  show("fillPath", draw { $0.addRects(inner); $0.fillPath(using: rule) })
  show("clip", draw { $0.addRects(inner); $0.clip(using: rule); $0.fill([CGRect(x: 0, y: 0, width: 8, height: 8)]) })
}
show("lines", draw { $0.move(to: square[0]); $0.addLine(to: square[1]); $0.addLine(to: square[2]); $0.fillPath() })
show("curves", draw {
  $0.move(to: square[0]); $0.addCurve(to: square[2], control1: square[1], control2: square[1])
  $0.addQuadCurve(to: square[0], control: square[3]); $0.fillPath()
})
show("addLines", draw { $0.addLines(between: square); $0.fillPath() })
show("arc", draw { $0.addArc(center: CGPoint(x: 4, y: 4), radius: 3, startAngle: 0, endAngle: 3, clockwise: false); $0.fillPath() })
show("arc2", draw { $0.move(to: square[0]); $0.addArc(tangent1End: square[1], tangent2End: square[2], radius: 3); $0.fillPath() })
show("segments", draw { $0.setLineWidth(2); $0.strokeLineSegments(between: square) })
show("dash", draw { $0.setLineWidth(2); $0.setLineDash(phase: 1, lengths: [2, 2]); $0.strokeLineSegments(between: square) })
show("clipRects", draw { $0.clip(to: inner); $0.fill(CGRect(x: 0, y: 0, width: 8, height: 8)) })
let image: CGImage = {
  let c = CGContext(data: nil, width: 2, height: 2, bitsPerComponent: 8, bytesPerRow: 8, space: CGColorSpaceCreateDeviceRGB(),
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  c.fill([CGRect(x: 0, y: 0, width: 1, height: 1)])
  return c.makeImage()!
}()
show("image", draw { $0.draw(image, in: CGRect(x: 0, y: 0, width: 4, height: 4)) })
show("tiled", draw { $0.draw(image, in: CGRect(x: 0, y: 0, width: 2, height: 2), byTiling: true) })
show("masking", image.copy(maskingColorComponents: [0, 0, 0, 0, 0, 0]) != nil)
let layer = CGLayer(CGContext(data: nil, width: 4, height: 4, bitsPerComponent: 8, bytesPerRow: 16, space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: 1)!,
                    size: CGSize(width: 2, height: 2), auxiliaryInfo: nil)!
layer.context!.fill(CGRect(x: 0, y: 0, width: 2, height: 2))
show("layer", draw { $0.draw(layer, at: CGPoint(x: 3, y: 3)) })
show("layerRect", draw { $0.draw(layer, in: CGRect(x: 0, y: 0, width: 5, height: 5)) })
show("textPosition", draw { $0.textPosition = CGPoint(x: 2, y: 3); print("textPosition.is", $0.textPosition) })

// paths
let m = CGMutablePath()
m.move(to: square[0]); m.addLine(to: square[1], transform: t); m.addQuadCurve(to: square[2], control: square[3])
m.addCurve(to: square[3], control1: square[0], control2: square[1]); m.closeSubpath()
show("path", path(m))
let m2 = CGMutablePath()
m2.addRect(inner[0]); m2.addRects(inner, transform: .init(translationX: 1, y: 2)); m2.addLines(between: square)
m2.addEllipse(in: inner[1]); m2.addRoundedRect(in: inner[0], cornerWidth: 1, cornerHeight: 2)
show("path2", path(m2))
let m3 = CGMutablePath()
m3.addRelativeArc(center: .zero, radius: 2, startAngle: 0, delta: 2)
m3.addArc(center: .zero, radius: 3, startAngle: 1, endAngle: 2, clockwise: true)
m3.addArc(tangent1End: square[1], tangent2End: square[2], radius: 1); m3.addPath(m, transform: t)
show("path3", path(m3))
show("dashed", path(m.copy(dashingWithPhase: 1, lengths: [2, 1])))
show("stroked", path(CGPath(rect: inner[0], transform: nil).copy(strokingWithWidth: 2, lineCap: .butt, lineJoin: .miter, miterLimit: 10)))
let ring = CGMutablePath(); ring.addRects(inner)
show("contains", [ring.contains(CGPoint(x: 4, y: 4)), ring.contains(CGPoint(x: 4, y: 4), using: .evenOdd),
                  ring.contains(CGPoint(x: 2, y: 2), transform: .init(translationX: 5, y: 5))])
let a = CGPath(rect: inner[0], transform: nil), b = CGPath(rect: CGRect(x: 4, y: 4, width: 6, height: 6), transform: nil)
show("union", path(a.union(b))); show("intersection", path(a.intersection(b))); show("subtracting", path(a.subtracting(b)))
show("xor", path(a.symmetricDifference(b))); show("lineSubtracting", path(a.lineSubtracting(b)))
show("lineIntersection", path(a.lineIntersection(b))); show("normalized", path(ring.normalized(using: .evenOdd)))
show("flattened", path(CGPath(ellipseIn: inner[1], transform: nil).flattened(threshold: 0.5)))
show("intersects", [a.intersects(b), ring.intersects(b, using: .evenOdd)])
show("separated", ring.componentsSeparated(using: .evenOdd).map(path))
show("rule", [CGPathFillRule(rawValue: 0) as Any, CGPathFillRule(rawValue: 1) as Any, CGPathFillRule(rawValue: 2) as Any])

// regions
typealias Area = CoreGraphics.Region
func area(_ name: String, _ region: Area) {
  print(name, region.rects.map { "\($0)" }, region.boundsRect, region.isEmpty, region.isRectOnly, region.isInfinite)
}
let one = Area(CGRect(x: 0, y: 0, width: 10, height: 10))
var two = Area(rects: [CGRect(x: 0, y: 0, width: 10, height: 10), CGRect(x: 5, y: 5, width: 10, height: 10)])
area("region.one", one); area("region.two", two); area("region.empty", Area(CGRect.zero)); area("region.infinite", .infinite)
area("region.xy", Area(x: (1, 4), y: (2, 8)))
area("region.fraction", Area(CGRect(x: 0.3, y: 0.3, width: 2.2, height: 2.2)))
show("region.debug", two.debugDescription)
show("region.mirror", Mirror(reflecting: one).children.map { "\($0.label ?? "-")=\($0.value)" })
show("region.bounds", two.bounds as Any)
show("region.bounds.empty", Area(CGRect.zero).bounds as Any)
show("region.collection", two.map { "\($0.x) \($0.y)" })
show("region.count", [two.count, one.distance(from: one.startIndex, to: one.endIndex), two[two.index(before: two.endIndex)].x.lowerBound] as [Any])
show("region.contains", [two.contains(CGPoint(x: 12, y: 12)), two.contains(CGPoint(x: 12, y: 2)),
                         two.contains(CGRect(x: 1, y: 1, width: 2, height: 2)), two.isSuperset(of: one),
                         one.isSuperset(of: two), one.isDisjoint(with: two), one == one, one == two])
var u = one; u.formUnion(CGRect(x: 20, y: 0, width: 5, height: 5)); area("region.union", u)
var i = two; i.formIntersection(CGRect(x: 3, y: 3, width: 10, height: 10)); area("region.intersect", i)
var x = two; x.formSymmetricDifference(one); area("region.xor", x)
var m4 = two; m4.subtract(CGRect(x: 2, y: 2, width: 4, height: 4)); area("region.subtract", m4)
area("region.inset", m4.insetBy(dx: 1, dy: 1)); area("region.grow", u.insetBy(dx: -1, dy: -2))
var ap = two; ap.apply(CGAffineTransform(scaleX: 2, y: 3)); area("region.apply", ap)
var ro = one; ro.apply(CGAffineTransform(rotationAngle: 0.5)); area("region.rotate", ro)
var op = Area(CGRect(x: 1, y: 1, width: 3, height: 3)); op.apply([.transform(0.5, 0.5, 0.25, 0), .round(.toNearestOrAwayFromZero, 1)])
area("region.operations", op)
show("region.data", two.dataRepresentation.map { String(format: "%02x", $0) }.joined())
show("region.data.back", Area(dataRepresentation: two.dataRepresentation) == two)
json("region.json", one)
show("region.contourPath", path(m4.contourPath(options: [])))
show("region.contourPath.noholes", path(m4.contourPath(options: .excludeHoles)))
show("region.contour", m4.contour(options: []).map { $0.map { "\($0)" } })
show("region.subregions", u.subregions(options: []).map { $0.rects.map { "\($0)" } })
var corners = one; corners.formUnion(CGRect(x: 10, y: 10, width: 5, height: 5))
show("region.corner", path(corners.contourPath(options: [])))
show("region.corner.include", path(corners.contourPath(options: .includeCornerIntersections)))
show("region.subregions.holes", m4.subregions(options: []).map { $0.rects.map { "\($0)" } })
show("region.subregions.noholes", m4.subregions(options: .excludeHoles).map { $0.rects.map { "\($0)" } })
show("region.options", [Area.ContourOptions.excludeHoles.rawValue, Area.ContourOptions.includeCornerIntersections.rawValue])
var tri = Area(filling: [[CGPoint(x: 0, y: 0), CGPoint(x: 10, y: 0), CGPoint(x: 0, y: 10)]], rule: .winding)
area("region.polygon", tri)
area("region.path", Area(filling: CGPath(ellipseIn: inner[0], transform: nil), rule: .evenOdd))
tri.subtract(tri)
area("region.none", tri)
print("done")
