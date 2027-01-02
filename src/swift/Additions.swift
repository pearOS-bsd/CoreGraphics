// What the CoreGraphics Swift overlay of macOS 26 has beyond the last published one (Swift 5.3).  BSD-2-Clause.
// Written from the export names of macOS 26.7.2, the declarations of its public Swift interface, and the behaviour
// observed with test/swift/overlay_test.swift run against Apple's library.

@_exported import CoreFoundation
@_exported import CoreGraphics
import Darwin

// MARK: - Nearly equal

public protocol NearlyEquatable {
  func isNearlyEqual(to other: Self, tolerance: CGFloat) -> Bool
}

@usableFromInline
internal let finity: Range<CGFloat> = -CGFloat.greatestFiniteMagnitude / 2 ..< CGFloat.greatestFiniteMagnitude / 2

extension CGFloat: NearlyEquatable {
  public func isNearlyEqual(to other: CGFloat, tolerance: CGFloat) -> Bool {
    // relative to the larger magnitude, absolute below 1
    return self == other || (isFinite && other.isFinite && abs(self - other) <= tolerance * Swift.max(1, abs(self), abs(other)))
  }
}

extension CGPoint: NearlyEquatable {
  public func isNearlyEqual(to other: CGPoint, tolerance: CGFloat) -> Bool {
    return x.isNearlyEqual(to: other.x, tolerance: tolerance) && y.isNearlyEqual(to: other.y, tolerance: tolerance)
  }
}

extension CGSize: NearlyEquatable {
  public func isNearlyEqual(to other: CGSize, tolerance: CGFloat) -> Bool {
    return width.isNearlyEqual(to: other.width, tolerance: tolerance)
      && height.isNearlyEqual(to: other.height, tolerance: tolerance)
  }
}

extension CGVector: NearlyEquatable {
  public func isNearlyEqual(to other: CGVector, tolerance: CGFloat) -> Bool {
    return dx.isNearlyEqual(to: other.dx, tolerance: tolerance) && dy.isNearlyEqual(to: other.dy, tolerance: tolerance)
  }
}

extension CGRect: NearlyEquatable {
  public func isNearlyEqual(to other: CGRect, tolerance: CGFloat) -> Bool {
    let a = standardized, b = other.standardized
    return a.origin.isNearlyEqual(to: b.origin, tolerance: tolerance) && a.size.isNearlyEqual(to: b.size, tolerance: tolerance)
  }
}

private let nearlyTolerance: CGFloat = 1.4901161193847656e-08

@_cdecl("CGFloatNearlyEqualToFloat")
@usableFromInline
internal func CGFloatNearlyEqualToFloat(_ lhs: CGFloat, _ rhs: CGFloat) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: nearlyTolerance)
}

@_cdecl("CGFloatNearlyEqualToFloatWithTolerance")
@usableFromInline
internal func CGFloatNearlyEqualToFloatWithTolerance(_ lhs: CGFloat, _ rhs: CGFloat, _ tolerance: CGFloat) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: tolerance)
}

@_cdecl("CGPointNearlyEqualToPoint")
@usableFromInline
internal func CGPointNearlyEqualToPoint(_ lhs: CGPoint, _ rhs: CGPoint) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: nearlyTolerance)
}

@_cdecl("CGPointNearlyEqualToPointWithTolerance")
@usableFromInline
internal func CGPointNearlyEqualToPointWithTolerance(_ lhs: CGPoint, _ rhs: CGPoint, _ tolerance: CGFloat) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: tolerance)
}

@_cdecl("CGSizeNearlyEqualToSize")
@usableFromInline
internal func CGSizeNearlyEqualToSize(_ lhs: CGSize, _ rhs: CGSize) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: nearlyTolerance)
}

@_cdecl("CGSizeNearlyEqualToSizeWithTolerance")
@usableFromInline
internal func CGSizeNearlyEqualToSizeWithTolerance(_ lhs: CGSize, _ rhs: CGSize, _ tolerance: CGFloat) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: tolerance)
}

@_cdecl("CGRectNearlyEqualToRect")
@usableFromInline
internal func CGRectNearlyEqualToRect(_ lhs: CGRect, _ rhs: CGRect) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: nearlyTolerance)
}

@_cdecl("CGRectNearlyEqualToRectWithTolerance")
@usableFromInline
internal func CGRectNearlyEqualToRectWithTolerance(_ lhs: CGRect, _ rhs: CGRect, _ tolerance: CGFloat) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: tolerance)
}

extension Double {
  public static var defaultTolerance: CGFloat { return 1.4901161193847656e-08 }
}

extension Float {
  public static var defaultTolerance: CGFloat { return 7.62939453125e-06 }
}

@_cdecl("CGVectorNearlyEqualToVector")
@usableFromInline
internal func CGVectorNearlyEqualToVector(_ lhs: CGVector, _ rhs: CGVector) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: nearlyTolerance)
}

@_cdecl("CGVectorNearlyEqualToVectorWithTolerance")
@usableFromInline
internal func CGVectorNearlyEqualToVectorWithTolerance(_ lhs: CGVector, _ rhs: CGVector, _ tolerance: CGFloat) -> Bool {
  return lhs.isNearlyEqual(to: rhs, tolerance: tolerance)
}

// MARK: - Ranges of CGFloat

public protocol FloatRangeExpression {
  var bounded: Range<CGFloat> { get }
}

extension Range: FloatRangeExpression where Bound == CGFloat {
  public var bounded: Range<CGFloat> { return self }
}

extension PartialRangeFrom: FloatRangeExpression where Bound == CGFloat {
  public var bounded: Range<CGFloat> { return lowerBound ..< finity.upperBound }
}

extension PartialRangeUpTo: FloatRangeExpression where Bound == CGFloat {
  public var bounded: Range<CGFloat> { return finity.lowerBound ..< upperBound }
}

// MARK: - Bitmap information

extension CGImageAlphaInfo: CaseIterable, CustomDebugStringConvertible {
  public static let allCases: [CGImageAlphaInfo] = [
    .none, .premultipliedLast, .premultipliedFirst, .last, .first, .noneSkipLast, .noneSkipFirst, .alphaOnly,
  ]
  @_alwaysEmitIntoClient
  public var debugDescription: String {
    switch self {
    case .none: return "none"
    case .premultipliedLast: return "premultipliedLast"
    case .premultipliedFirst: return "premultipliedFirst"
    case .last: return "last"
    case .first: return "first"
    case .noneSkipLast: return "noneSkipLast"
    case .noneSkipFirst: return "noneSkipFirst"
    case .alphaOnly: return "alphaOnly"
    default: return "init(rawValue: \(rawValue))"
    }
  }
}

extension CGImageComponentInfo: CaseIterable, CustomDebugStringConvertible {
  public static let allCases: [CGImageComponentInfo] = [.integer, .float]
  @_alwaysEmitIntoClient
  public var debugDescription: String {
    switch self {
    case .integer: return "integer"
    case .float: return "float"
    default: return "init(rawValue: \(rawValue))"
    }
  }
}

extension CGImageByteOrderInfo: CaseIterable, CustomDebugStringConvertible {
  public static let allCases: [CGImageByteOrderInfo] = [
    .orderDefault, .order16Little, .order32Little, .order16Big, .order32Big,
  ]
  @_alwaysEmitIntoClient
  public var debugDescription: String {
    switch self {
    case .orderDefault: return "orderDefault"
    case .order16Little: return "order16Little"
    case .order32Little: return "order32Little"
    case .order16Big: return "order16Big"
    case .order32Big: return "order32Big"
    default: return "init(rawValue: \(rawValue))"
    }
  }
}

extension CGImagePixelFormatInfo: CaseIterable, CustomDebugStringConvertible {
  public static let allCases: [CGImagePixelFormatInfo] = [.packed, .RGB555, .RGB565, .RGB101010, .RGBCIF10]
  @_alwaysEmitIntoClient
  public var debugDescription: String {
    switch self {
    case .packed: return "packed"
    case .RGB555: return "RGB555"
    case .RGB565: return "RGB565"
    case .RGB101010: return "RGB101010"
    case .RGBCIF10: return "RGBCIF10"
    default: return "init(rawValue: \(rawValue))"
    }
  }
}

// The parts of CGBitmapInfo, as the public interface declares them (emitted into the client).
extension CGBitmapInfo {
  @_alwaysEmitIntoClient public var alpha: CGImageAlphaInfo {
    get { return CGImageAlphaInfo(rawValue: rawValue & CGBitmapInfo.__alphaInfoMask.rawValue)! }
    set { self = CGBitmapInfo(rawValue: (rawValue & ~CGBitmapInfo.__alphaInfoMask.rawValue) | newValue.rawValue) }
  }
  @_alwaysEmitIntoClient public var component: CGImageComponentInfo {
    get { return CGImageComponentInfo(rawValue: rawValue & CGBitmapInfo.__componentInfoMask.rawValue)! }
    set { self = CGBitmapInfo(rawValue: (rawValue & ~CGBitmapInfo.__componentInfoMask.rawValue) | newValue.rawValue) }
  }
  @_alwaysEmitIntoClient public var byteOrder: CGImageByteOrderInfo {
    get { return CGImageByteOrderInfo(rawValue: rawValue & CGBitmapInfo.__byteOrderInfoMask.rawValue)! }
    set { self = CGBitmapInfo(rawValue: (rawValue & ~CGBitmapInfo.__byteOrderInfoMask.rawValue) | newValue.rawValue) }
  }
  @_alwaysEmitIntoClient public var pixelFormat: CGImagePixelFormatInfo {
    get { return CGImagePixelFormatInfo(rawValue: rawValue & CGBitmapInfo.__pixelFormatInfoMask.rawValue)! }
    set { self = CGBitmapInfo(rawValue: (rawValue & ~CGBitmapInfo.__pixelFormatInfoMask.rawValue) | newValue.rawValue) }
  }
}

extension CGBitmapInfo: CustomDebugStringConvertible, CustomReflectable {
  @_alwaysEmitIntoClient
  public var debugDescription: String {
    return "CGBitmapInfo(alpha: .\(alpha), component: .\(component), byteOrder: .\(byteOrder), pixelFormat: .\(pixelFormat))"
  }
  @_alwaysEmitIntoClient
  public var customMirror: Mirror {
    let children: KeyValuePairs<String, Any> = ["alpha": alpha, "component": component, "byteOrder": byteOrder,
                                                "pixelFormat": pixelFormat]
    return Mirror(self, children: children, displayStyle: .struct)
  }
}

// MARK: - Path operations (macOS 13)

extension CGPath {
  public func union(_ other: CGPath, using rule: CGPathFillRule = .winding) -> CGPath {
    return __union(other: other, eoFill: rule == .evenOdd)!
  }

  public func intersection(_ other: CGPath, using rule: CGPathFillRule = .winding) -> CGPath {
    return __intersection(other: other, eoFill: rule == .evenOdd)!
  }

  public func subtracting(_ other: CGPath, using rule: CGPathFillRule = .winding) -> CGPath {
    return __subtracting(other: other, eoFill: rule == .evenOdd)!
  }

  public func symmetricDifference(_ other: CGPath, using rule: CGPathFillRule = .winding) -> CGPath {
    return __symmetricDifference(other: other, eoFill: rule == .evenOdd)!
  }

  public func lineSubtracting(_ other: CGPath, using rule: CGPathFillRule = .winding) -> CGPath {
    return __lineSubtracting(other: other, eoFill: rule == .evenOdd)!
  }

  public func lineIntersection(_ other: CGPath, using rule: CGPathFillRule = .winding) -> CGPath {
    return __lineIntersection(other: other, eoFill: rule == .evenOdd)!
  }

  public func normalized(using rule: CGPathFillRule = .winding) -> CGPath {
    return __normalized(eoFill: rule == .evenOdd)!
  }

  public func flattened(threshold: CGFloat) -> CGPath {
    return __flattened(threshold: threshold)!
  }

  public func intersects(_ other: CGPath, using rule: CGPathFillRule = .winding) -> Bool {
    return __intersects(other: other, eoFill: rule == .evenOdd)
  }

  public func componentsSeparated(using rule: CGPathFillRule = .winding) -> [CGPath] {
    return __componentsSeparated(eoFill: rule == .evenOdd) as? [CGPath] ?? []
  }
}

// MARK: - Events

extension CGEvent {
  public var data: CFData? {
    return __data(allocator: kCFAllocatorDefault)
  }
}

// MARK: - Tone mapping of an image

extension CGContext {
  public func draw(_ image: CGImage, in rect: CGRect, by toneMapping: CGToneMapping = .default,
                   options: CFDictionary?) -> Bool {
    return __draw(in: rect, image: image, applying: toneMapping, options: options)
  }
}
