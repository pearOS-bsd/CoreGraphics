// CoreGraphics.Region, the Swift value for an area made of rectangles with CGFloat sides.  BSD-2-Clause.
// It is not in Apple's public interface: written from the export names of macOS 26.7.2, the requirements of its
// opaque result types (read from the type descriptors) and the behaviour observed with test/swift (the index fields,
// the data bytes, the contour order and what a polygon must be are all as Apple's library answers there).

@_exported import CoreFoundation
@_exported import CoreGraphics
import Darwin
import Foundation
import _CGRegionSPI

public struct Region {
  // The shape as bands, top to bottom: a band holds the x pairs segments[start ..< next start] from its y to the next
  // band's y.  The last band is empty and only closes the area.  An empty region has no band at all.
  private struct Span: Equatable {
    var y: CGFloat
    var start: Int
  }
  private var spans: [Span] = []
  private var segments: [CGFloat] = []

  private init(bands: [(y: CGFloat, x: [CGFloat])]) {
    var last: [CGFloat] = []
    for band in bands where band.x != last {
      spans.append(Span(y: band.y, start: segments.count))
      segments += band.x
      last = band.x
    }
  }

  private func xs(_ i: Int) -> ArraySlice<CGFloat> {
    return segments[spans[i].start ..< (i + 1 < spans.count ? spans[i + 1].start : segments.count)]
  }

  // Every set operation is one sweep: keep says which points belong, from "in a" and "in b".
  private static func combine(_ a: Region, _ b: Region, _ keep: (Bool, Bool) -> Bool) -> Region {
    var bands: [(y: CGFloat, x: [CGFloat])] = []
    var ia = 0, ib = 0
    var xa: ArraySlice<CGFloat> = [], xb: ArraySlice<CGFloat> = []
    while ia < a.spans.count || ib < b.spans.count {
      let ya = ia < a.spans.count ? a.spans[ia].y : CGFloat.infinity
      let yb = ib < b.spans.count ? b.spans[ib].y : CGFloat.infinity
      let y = Swift.min(ya, yb)
      if ya == y { xa = a.xs(ia); ia += 1 }
      if yb == y { xb = b.xs(ib); ib += 1 }
      var out: [CGFloat] = []
      var i = xa.startIndex, j = xb.startIndex
      var ina = false, inb = false, inside = false
      while i < xa.endIndex || j < xb.endIndex {
        let p = i < xa.endIndex ? xa[i] : CGFloat.infinity, q = j < xb.endIndex ? xb[j] : CGFloat.infinity
        let x = Swift.min(p, q)
        if i < xa.endIndex && p == x { ina.toggle(); i += 1 }
        if j < xb.endIndex && q == x { inb.toggle(); j += 1 }
        if keep(ina, inb) != inside {
          inside.toggle()
          // two spans that touch are one
          if out.last == x { out.removeLast() } else { out.append(x) }
        }
      }
      bands.append((y, out))
    }
    return Region(bands: bands)
  }

  private init(x0: CGFloat, x1: CGFloat, y0: CGFloat, y1: CGFloat) {
    if x0 < x1 && y0 < y1 { self.init(bands: [(y0, [x0, x1]), (y1, [])]) } else { self.init(bands: []) }
  }

  // Union of many, pairing them so a long list stays cheap.
  private static func union(_ parts: [Region]) -> Region {
    var parts = parts
    while parts.count > 1 {
      var next: [Region] = []
      for i in stride(from: 0, to: parts.count, by: 2) {
        next.append(i + 1 < parts.count ? combine(parts[i], parts[i + 1], { $0 || $1 }) : parts[i])
      }
      parts = next
    }
    return parts.first ?? Region(bands: [])
  }

  @_alwaysEmitIntoClient public init() {
    self.init(CGRect.zero)
  }

  public init(_ rect: CGRect) {
    if rect.isNull { self.init(bands: []); return }
    self.init(x0: rect.minX, x1: rect.maxX, y0: rect.minY, y1: rect.maxY)
  }

  public init(x: (lower: CGFloat, upper: CGFloat), y: (lower: CGFloat, upper: CGFloat)) {
    self.init(x0: x.lower, x1: x.upper, y0: y.lower, y1: y.upper)
  }

  public init(rects: some Sequence<CGRect>) {
    self = Region.union(rects.map { Region($0) })
  }

  public init(cgRegion: CGRegion) {
    var parts: [Region] = []
    if let iterator = CGRegionEnumeratorCreate(cgRegion) {
      while let rect = CGRegionEnumeratorGetNextRect(iterator) { parts.append(Region(rect.pointee)) }
      CGRegionEnumeratorRelease(iterator)
    }
    self = Region.union(parts)
  }

  // A CGRegion holds whole pixels in 32 bits: larger coordinates (the infinite region) stop at that range.
  public var cgRegion: CGRegion {
    let limit: CGFloat = 2147483000
    let range = CGRect(x: -limit, y: -limit, width: 2 * limit, height: 2 * limit)
    var out = CGRegionCreateEmptyRegion()
    for rect in rects {
      out = CGRegionCreateUnionWithRegion(out, CGRegionCreateWithRect(rect.intersection(range)))
    }
    return out
  }

  public init(filling path: CGPath, rule: CGPathFillRule) {
    var polygons: [[CGPoint]] = []
    var current: [CGPoint] = []
    var curved = false
    func finish() {
      if !curved && !current.isEmpty { polygons.append(current) }
      current = []
      curved = false
    }
    path.applyWithBlock { element in
      switch element.pointee.type {
      case .moveToPoint: finish(); current = [element.pointee.points[0]]
      case .addLineToPoint: current.append(element.pointee.points[0])
      case .closeSubpath: break
      default: curved = true
      }
    }
    finish()
    self.init(filling: polygons, rule: rule)
  }

  // Only polygons whose edges (the closing one too) are all horizontal or vertical count; the others are left out.
  public init(filling polygons: some Sequence<some Sequence<CGPoint>>, rule: CGPathFillRule) {
    var edges: [(x: CGFloat, y0: CGFloat, y1: CGFloat, turn: Int)] = []
    for polygon in polygons {
      let points = Array(polygon)
      let pairs = points.indices.map { (points[$0], points[($0 + 1) % points.count]) }
      if pairs.contains(where: { $0.0.x != $0.1.x && $0.0.y != $0.1.y }) { continue }
      for (a, b) in pairs where a.x == b.x && a.y != b.y {
        edges.append((a.x, Swift.min(a.y, b.y), Swift.max(a.y, b.y), a.y < b.y ? 1 : -1))
      }
    }
    edges.sort { $0.x < $1.x }
    let ys = Set(edges.flatMap { [$0.y0, $0.y1] }).sorted()
    var bands: [(y: CGFloat, x: [CGFloat])] = []
    for y in ys {
      var out: [CGFloat] = []
      var winding = 0, count = 0, inside = false
      for edge in edges where edge.y0 <= y && y < edge.y1 {
        winding += edge.turn
        count += 1
        let now = rule == .evenOdd ? count & 1 == 1 : winding != 0
        if now != inside {
          inside = now
          if out.last == edge.x { out.removeLast() } else { out.append(edge.x) }
        }
      }
      bands.append((y, out))
    }
    self.init(bands: bands)
  }

  public static var infinite: Region {
    return Region(CGRect.infinite)
  }

  public var isEmpty: Bool { return spans.isEmpty }
  public var isInfinite: Bool { return self == Region.infinite }
  @_alwaysEmitIntoClient public var isRect: Bool { return isRectOnly }
  public var isRectOnly: Bool { return spans.count == 2 && segments.count == 2 }

  public var boundsRect: CGRect {
    guard let b = bounds else { return .null }
    return CGRect(x: b.x.lowerBound, y: b.y.lowerBound,
                  width: b.x.upperBound - b.x.lowerBound, height: b.y.upperBound - b.y.lowerBound)
  }

  public var bounds: (x: Range<CGFloat>, y: Range<CGFloat>)? {
    if isEmpty { return nil }
    var lo = CGFloat.infinity, hi = -CGFloat.infinity
    for i in spans.indices {
      let x = xs(i)
      if let first = x.first, let last = x.last { lo = Swift.min(lo, first); hi = Swift.max(hi, last) }
    }
    return (lo ..< hi, spans[0].y ..< spans[spans.count - 1].y)
  }

  @_alwaysEmitIntoClient public var area: CGFloat {
    return rects.reduce(0) { $0 + $1.width * $1.height }
  }

  public func contains(_ point: CGPoint) -> Bool {
    guard let i = spans.lastIndex(where: { $0.y <= point.y }) else { return false }
    return xs(i).filter { $0 <= point.x }.count & 1 == 1
  }

  public func contains(_ rect: CGRect) -> Bool { return Region(rect).isSubset(of: self) }

  public func isSuperset(of other: Region) -> Bool {
    return Region.combine(other, self, { $0 && !$1 }).isEmpty
  }

  public func isDisjoint(with other: Region) -> Bool {
    return Region.combine(self, other, { $0 && $1 }).isEmpty
  }

  public mutating func formUnion(_ other: Region) { self = Region.combine(self, other, { $0 || $1 }) }
  public mutating func formUnion(_ rect: CGRect) { formUnion(Region(rect)) }

  public mutating func formIntersection(_ other: Region) { self = Region.combine(self, other, { $0 && $1 }) }
  public mutating func formIntersection(_ rect: CGRect) { formIntersection(Region(rect)) }

  public mutating func formSymmetricDifference(_ other: Region) { self = Region.combine(self, other, { $0 != $1 }) }
  public mutating func formSymmetricDifference(_ rect: CGRect) { formSymmetricDifference(Region(rect)) }

  public mutating func subtract(_ other: Region) { self = Region.combine(self, other, { $0 && !$1 }) }
  public mutating func subtract(_ rect: CGRect) { subtract(Region(rect)) }

  public func insetBy(dx: CGFloat, dy: CGFloat) -> Region {
    // A point is in the inset area when the whole span of (dx, dy) around it is inside; negative values grow it.
    var out = self
    if dx < 0 || dy < 0 {
      let gx = Swift.max(-dx, 0), gy = Swift.max(-dy, 0)
      out = Region(rects: out.rects.map { $0.insetBy(dx: -gx, dy: -gy) })
    }
    if dx > 0 || dy > 0 {
      let sx = Swift.max(dx, 0), sy = Swift.max(dy, 0)
      let frame = out.boundsRect.insetBy(dx: -sx - 1, dy: -sy - 1)
      var outside = Region(frame)
      outside.subtract(out)
      out.subtract(Region(rects: outside.rects.map { $0.insetBy(dx: -sx, dy: -sy) }))
    }
    return out
  }

  public enum Operation {
    case round(FloatingPointRoundingRule, CGFloat)
    case transform(CGFloat, CGFloat, CGFloat, CGFloat)
  }

  public mutating func apply(_ transform: CGAffineTransform) {
    self = Region(rects: rects.map { $0.applying(transform) })
  }

  public mutating func apply(_ operations: some Collection<Operation>) {
    var rects = Array(self.rects)
    for operation in operations {
      switch operation {
      case let .round(rule, scale):
        rects = rects.map { r in
          let x0 = (r.minX * scale).rounded(rule) / scale, y0 = (r.minY * scale).rounded(rule) / scale
          let x1 = (r.maxX * scale).rounded(rule) / scale, y1 = (r.maxY * scale).rounded(rule) / scale
          return CGRect(x: x0, y: y0, width: x1 - x0, height: y1 - y0)
        }
      case let .transform(sx, sy, tx, ty):
        rects = rects.map { $0.applying(CGAffineTransform(a: sx, b: 0, c: 0, d: sy, tx: tx, ty: ty)) }
      }
    }
    self = Region(rects: rects)
  }

  public var rects: some BidirectionalCollection<CGRect> {
    return lazy.map { CGRect(x: $0.x.lowerBound, y: $0.y.lowerBound,
                             width: $0.x.upperBound - $0.x.lowerBound, height: $0.y.upperBound - $0.y.lowerBound) }
  }

  public struct ContourOptions: OptionSet {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static var includeCornerIntersections: ContourOptions { return ContourOptions(rawValue: 1) }
    public static var excludeHoles: ContourOptions { return ContourOptions(rawValue: 2) }
  }

  public struct Points: RandomAccessCollection {
    let points: [CGPoint]
    public var startIndex: Int { return 0 }
    public var endIndex: Int { return points.count }
    public subscript(position: Int) -> CGPoint { return points[position] }
  }

  public func contour(options: ContourOptions) -> some Sequence<Points> {
    return contours(options)
  }

  public func contourPath(options: ContourOptions) -> CGPath {
    let path = CGMutablePath()
    for contour in contours(options) {
      path.addLines(between: contour.points)
      path.closeSubpath()
    }
    return path
  }

  public func subregions(options: ContourOptions) -> some Sequence<Region> {
    var whole = self
    if options.contains(.excludeHoles) {
      whole = Region.union(contours(options).map { Region(filling: [$0.points], rule: .winding) })
    }
    return whole.components(corners: options.contains(.includeCornerIntersections))
  }

  // The connected parts, in the order of their outer contours.
  private func components(corners: Bool) -> [Region] {
    var parts = Array(rects)
    var found: [(start: CGPoint, region: Region)] = []
    while let seed = parts.popLast() {
      var group = [seed]
      var i = 0
      while i < group.count {
        let a = group[i]
        i += 1
        var rest: [CGRect] = []
        for b in parts {
          let w = Swift.min(a.maxX, b.maxX) - Swift.max(a.minX, b.minX)
          let h = Swift.min(a.maxY, b.maxY) - Swift.max(a.minY, b.minY)
          if w >= 0 && h >= 0 && (w > 0 || h > 0 || corners) { group.append(b) } else { rest.append(b) }
        }
        parts = rest
      }
      let region = Region(rects: group)
      let outer = region.contours(corners ? [.includeCornerIntersections, .excludeHoles] : .excludeHoles)
      found.append((outer.last?.points.first ?? .zero, region))
    }
    return found.sorted { ($0.start.y, $0.start.x) < ($1.start.y, $1.start.x) }.map { $0.region }
  }

  // The outlines: every rectangle side with no neighbour, joined end to end with the area to one side, so outer
  // outlines run one way and holes the other.  Each starts at the foot of its rightmost lowest rising side and repeats
  // that point at its end; they come by that point, top to bottom, then left to right.
  private func contours(_ options: ContourOptions) -> [Points] {
    struct Key: Hashable { let x, y: CGFloat }
    let list = Array(rects)
    if list.isEmpty { return [] }
    let xs = Set(list.flatMap { [$0.minX, $0.maxX] }).sorted()
    let ys = spans.map { $0.y }
    let w = xs.count - 1, h = ys.count - 1
    var cells = [Bool](repeating: false, count: w * h)
    for r in list {
      let i0 = xs.firstIndex(of: r.minX)!, i1 = xs.firstIndex(of: r.maxX) ?? w
      let j0 = ys.firstIndex(of: r.minY)!, j1 = ys.firstIndex(of: r.maxY) ?? h
      for j in j0 ..< j1 { for i in i0 ..< i1 { cells[j * w + i] = true } }
    }
    func filled(_ i: Int, _ j: Int) -> Bool { return i >= 0 && j >= 0 && i < w && j < h && cells[j * w + i] }
    var edges: [(a: Key, b: Key)] = []
    func edge(_ ax: Int, _ ay: Int, _ bx: Int, _ by: Int) {
      edges.append((Key(x: xs[ax], y: ys[ay]), Key(x: xs[bx], y: ys[by])))
    }
    for j in 0 ..< h {
      for i in 0 ..< w where filled(i, j) {
        if !filled(i, j - 1) { edge(i, j, i + 1, j) }
        if !filled(i + 1, j) { edge(i + 1, j, i + 1, j + 1) }
        if !filled(i, j + 1) { edge(i + 1, j + 1, i, j + 1) }
        if !filled(i - 1, j) { edge(i, j + 1, i, j) }
      }
    }
    var from: [Key: [Int]] = [:]
    for (k, e) in edges.enumerated() { from[e.a, default: []].append(k) }
    // where two cells touch by a corner, turn with the same cell, or across to the other one
    let sign: CGFloat = options.contains(.includeCornerIntersections) ? -1 : 1
    func follow(_ k: Int) -> Int {
      let (a, b) = edges[k]
      let out = from[b]!
      if out.count == 1 { return out[0] }
      return out.first { sign * ((b.x - a.x) * (edges[$0].b.y - b.y) - (b.y - a.y) * (edges[$0].b.x - b.x)) > 0 } ?? out[0]
    }
    var used = [Bool](repeating: false, count: edges.count)
    var rings: [[CGPoint]] = []
    for first in edges.indices where !used[first] {
      var ring: [Key] = []
      var k = first
      repeat {
        used[k] = true
        ring.append(edges[k].a)
        k = follow(k)
      } while k != first && !used[k]
      var corners: [CGPoint] = []
      var area: CGFloat = 0
      for i in ring.indices {
        let a = ring[(i + ring.count - 1) % ring.count], b = ring[i], c = ring[(i + 1) % ring.count]
        area += b.x * c.y - c.x * b.y
        if (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x) != 0 { corners.append(CGPoint(x: b.x, y: b.y)) }
      }
      if area < 0 && options.contains(.excludeHoles) { continue }
      let bottom = corners.map { $0.y }.max()!
      let start = corners.indices.filter { corners[$0].y == bottom && corners[($0 + 1) % corners.count].y < bottom }
        .max { corners[$0].x < corners[$1].x }!
      var closed = Array(corners[start...]) + Array(corners[..<start])
      closed.append(closed[0])
      rings.append(closed)
    }
    return rings.sorted { ($0[0].y, $0[0].x) < ($1[0].y, $1[0].x) }.map { Points(points: $0) }
  }

  public struct Index: Comparable {
    let spanIndex: Int
    let segmentIndex: Int
    public static func < (lhs: Index, rhs: Index) -> Bool { return lhs.segmentIndex < rhs.segmentIndex }
    public static func == (lhs: Index, rhs: Index) -> Bool { return lhs.segmentIndex == rhs.segmentIndex }
  }
}

extension Region: BidirectionalCollection {
  public var startIndex: Index { return Index(spanIndex: 0, segmentIndex: 0) }
  public var endIndex: Index { return Index(spanIndex: spans.count, segmentIndex: segments.count) }
  public func index(after i: __owned Index) -> Index {
    let segment = i.segmentIndex + 2
    if segment >= segments.count { return endIndex }
    var span = i.spanIndex
    while span + 1 < spans.count && spans[span + 1].start <= segment { span += 1 }
    return Index(spanIndex: span, segmentIndex: segment)
  }
  public func index(before i: __owned Index) -> Index {
    let segment = i.segmentIndex - 2
    var span = Swift.min(i.spanIndex, spans.count - 1)
    while spans[span].start > segment { span -= 1 }
    return Index(spanIndex: span, segmentIndex: segment)
  }
  public func distance(from start: Index, to end: Index) -> Int { return (end.segmentIndex - start.segmentIndex) / 2 }
  public subscript(position: Index) -> (x: Range<CGFloat>, y: Range<CGFloat>) {
    return (segments[position.segmentIndex] ..< segments[position.segmentIndex + 1],
            spans[position.spanIndex].y ..< spans[position.spanIndex + 1].y)
  }
}

// The element is one rectangle as its two ranges; the members over it are emitted into the client.
extension Region: SetAlgebra {
  @_alwaysEmitIntoClient public init(arrayLiteral elements: (x: Range<CGFloat>, y: Range<CGFloat>)...) {
    self.init(rects: elements.map { CGRect(x: $0.x.lowerBound, y: $0.y.lowerBound,
                                           width: $0.x.upperBound - $0.x.lowerBound, height: $0.y.upperBound - $0.y.lowerBound) })
  }
  @_alwaysEmitIntoClient public func union(_ other: Region) -> Region { var r = self; r.formUnion(other); return r }
  @_alwaysEmitIntoClient public func intersection(_ other: Region) -> Region { var r = self; r.formIntersection(other); return r }
  @_alwaysEmitIntoClient public func symmetricDifference(_ other: Region) -> Region { var r = self; r.formSymmetricDifference(other); return r }

  @_alwaysEmitIntoClient public func contains(_ member: (x: Range<CGFloat>, y: Range<CGFloat>)) -> Bool {
    return contains(CGRect(x: member.x.lowerBound, y: member.y.lowerBound,
                           width: member.x.upperBound - member.x.lowerBound, height: member.y.upperBound - member.y.lowerBound))
  }

  @discardableResult
  @_alwaysEmitIntoClient public mutating func insert(_ newMember: (x: Range<CGFloat>, y: Range<CGFloat>))
      -> (inserted: Bool, memberAfterInsert: (x: Range<CGFloat>, y: Range<CGFloat>)) {
    let inserted = !contains(newMember)
    formUnion(Region(x: (newMember.x.lowerBound, newMember.x.upperBound), y: (newMember.y.lowerBound, newMember.y.upperBound)))
    return (inserted, newMember)
  }

  @discardableResult
  @_alwaysEmitIntoClient public mutating func remove(_ member: (x: Range<CGFloat>, y: Range<CGFloat>))
      -> (x: Range<CGFloat>, y: Range<CGFloat>)? {
    let other = Region(x: (member.x.lowerBound, member.x.upperBound), y: (member.y.lowerBound, member.y.upperBound))
    let common = intersection(other)
    subtract(other)
    return common.bounds
  }

  @discardableResult
  @_alwaysEmitIntoClient public mutating func update(with newMember: (x: Range<CGFloat>, y: Range<CGFloat>))
      -> (x: Range<CGFloat>, y: Range<CGFloat>)? {
    let other = Region(x: (newMember.x.lowerBound, newMember.x.upperBound), y: (newMember.y.lowerBound, newMember.y.upperBound))
    let common = intersection(other)
    formUnion(other)
    return common.bounds
  }
}

extension Region: Hashable {
  public static func == (lhs: Region, rhs: Region) -> Bool { return lhs.spans == rhs.spans && lhs.segments == rhs.segments }
  public func hash(into hasher: inout Hasher) {
    for span in spans { hasher.combine(span.y) }
    hasher.combine(segments)
  }
  public var hashValue: Int {
    var hasher = Hasher()
    hash(into: &hasher)
    return hasher.finalize()
  }
}

// Coded as the list of rectangles, each its two ranges; the data form is x0, x1, y0, y1 of each, as doubles.
private struct CodedRect: Codable {
  let x: Range<CGFloat>
  let y: Range<CGFloat>
}

extension Region: Codable {
  public var dataRepresentation: Data {
    var values: [Double] = []
    for r in self {
      values += [Double(r.x.lowerBound), Double(r.x.upperBound), Double(r.y.lowerBound), Double(r.y.upperBound)]
    }
    return values.withUnsafeBufferPointer { Data(buffer: $0) }
  }

  public init?(dataRepresentation data: Data) {
    if data.count % 32 != 0 { return nil }
    var values = [Double](repeating: 0, count: data.count / 8)
    _ = values.withUnsafeMutableBytes { data.copyBytes(to: $0) }
    var parts: [Region] = []
    for i in stride(from: 0, to: values.count, by: 4) {
      if !(values[i] < values[i + 1] && values[i + 2] < values[i + 3]) { return nil }
      parts.append(Region(x0: CGFloat(values[i]), x1: CGFloat(values[i + 1]),
                          y0: CGFloat(values[i + 2]), y1: CGFloat(values[i + 3])))
    }
    self = Region.union(parts)
  }

  public init(from decoder: Decoder) throws {
    let list = try decoder.singleValueContainer().decode([CodedRect].self)
    self = Region.union(list.map { Region(x0: $0.x.lowerBound, x1: $0.x.upperBound, y0: $0.y.lowerBound, y1: $0.y.upperBound) })
  }

  public func encode(to encoder: Encoder) throws {
    var container = encoder.singleValueContainer()
    try container.encode(map { CodedRect(x: $0.x, y: $0.y) })
  }
}

// One rectangle as the mirror and the debug text show it.
private struct _Element: CustomStringConvertible {
  let x: Range<CGFloat>
  let y: Range<CGFloat>
  var description: String { return "(x: \(x.lowerBound) ..< \(x.upperBound), y: \(y.lowerBound) ..< \(y.upperBound))" }
}

extension Region: CustomReflectable, CustomDebugStringConvertible {
  public var customMirror: Mirror {
    return Mirror(self, unlabeledChildren: map { _Element(x: $0.x, y: $0.y) }, displayStyle: .set)
  }
  public var debugDescription: String {
    return "Region([" + map { _Element(x: $0.x, y: $0.y).description }.joined(separator: ", ") + "])"
  }
}
