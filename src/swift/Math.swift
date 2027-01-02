// The mathematics of CGFloat (libm on the native value), as macOS 26 exports it from CoreGraphics.  BSD-2-Clause.
// Generated once from the declarations of Apple's public Swift interface (names and signatures); the bodies are ours.

@_exported import CoreFoundation
@_exported import CoreGraphics
import Darwin

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func acos(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.acos(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func asin(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.asin(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func atan(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.atan(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func cos(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.cos(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func sin(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.sin(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func tan(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.tan(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func acosh(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.acosh(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func asinh(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.asinh(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func atanh(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.atanh(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func cosh(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.cosh(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func sinh(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.sinh(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func tanh(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.tanh(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func exp(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.exp(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func exp2(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.exp2(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func expm1(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.expm1(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func log(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.log(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func log10(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.log10(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func log1p(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.log1p(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func log2(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.log2(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func logb(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.logb(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func cbrt(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.cbrt(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func erf(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.erf(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func erfc(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.erfc(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func tgamma(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.tgamma(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func nearbyint(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.nearbyint(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func rint(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.rint(x.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func atan2(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.atan2(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func hypot(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.hypot(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func pow(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.pow(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func copysign(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.copysign(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func nextafter(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.nextafter(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func fdim(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.fdim(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func fmax(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.fmax(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func fmin(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
  return CGFloat(Darwin.fmin(lhs.native, rhs.native))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@available(swift, deprecated: 4.2, renamed: "scalbn")
@_transparent public func ldexp(_ x: CGFloat, _ n: Int) -> CGFloat {
  return CGFloat(Darwin.ldexp(x.native, n))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@available(swift, deprecated: 4.2, message: "use the exponent property.")
@_transparent public func ilogb(_ x: CGFloat) -> Int {
  return Int(x.exponent)
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func lgamma(_ x: CGFloat) -> (CGFloat, Int) {
  let (value, sign) = Darwin.lgamma(x.native)
  return (CGFloat(value), sign)
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func remquo(_ x: CGFloat, _ y: CGFloat) -> (CGFloat, Int) {
  let (rem, quo) = Darwin.remquo(x.native, y.native)
  return (CGFloat(rem), quo)
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func j0(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.j0(Double(x.native)))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func j1(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.j1(Double(x.native)))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func jn(_ n: Int, _ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.jn(n, Double(x.native)))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func y0(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.y0(Double(x.native)))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func y1(_ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.y1(Double(x.native)))
}

@available(macOS 10.9, iOS 7.0, tvOS 9.0, watchOS 2.0, visionOS 1.0, *)
@_transparent public func yn(_ n: Int, _ x: CGFloat) -> CGFloat {
  return CGFloat(Darwin.yn(n, Double(x.native)))
}

@_transparent public func nan(_ tag: String) -> CGFloat {
  return CGFloat(Darwin.nan(tag) as CGFloat.NativeType)
}
