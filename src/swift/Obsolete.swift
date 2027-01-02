// The names the overlay marks unavailable: exported as on macOS, never called by a program built since.  BSD-2-Clause.
// Generated once from the declarations of Apple's public Swift interface (names and signatures); the bodies are ours.

@_exported import CoreFoundation
@_exported import CoreGraphics
import Darwin

@available(*, unavailable, message: "Use == instead")
@_silgen_name("$s12CoreGraphics024CGAffineTransformEqualToD0ySbSo0cD0V_ADtF")
public func __obsolete_CGAffineTransformEqualToTransform(_ t1: CGAffineTransform, _ t2: CGAffineTransform) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "Use class var white/black/clear instead")
@_silgen_name("$s12CoreGraphics23CGColorGetConstantColorySo0C3RefaSgSo08CFStringG0aSgF")
public func __obsolete_CGColorGetConstantColor(_ colorName: CFString?) -> CGColor? { fatalError("unavailable") }

@available(*, unavailable, message: "Use == instead")
@_silgen_name("$s12CoreGraphics19CGColorEqualToColorySbSo0C3RefaSg_AEtF")
public func __obsolete_CGColorEqualToColor(_ color1: CGColor?, _ color2: CGColor?) -> Bool { fatalError("unavailable") }

@available(*, unavailable, renamed: "getter:CGColor.components(self:)")
@_silgen_name("$s12CoreGraphics20CGColorGetComponentsySPyAA7CGFloatVGSo0C3RefaSgF")
public func __obsolete_CGColorGetComponents(_ color: CGColor?) -> UnsafePointer<CGFloat> { fatalError("unavailable") }

@available(*, unavailable, message: "Use colorTable.count instead")
@_silgen_name("$s12CoreGraphics30CGColorSpaceGetColorTableCountySiSo0cD3RefaSgF")
public func __obsolete_CGColorSpaceGetColorTableCount(_ space: CGColorSpace?) -> Int { fatalError("unavailable") }

@available(*, unavailable, renamed: "CGColorSpace.colorTable(self:_:)")
@_silgen_name("$s12CoreGraphics25CGColorSpaceGetColorTableyySo0cD3RefaSg_Spys5UInt8VGtF")
public func __obsolete_CGColorSpaceGetColorTable(_ space: CGColorSpace?, _ table: UnsafeMutablePointer<UInt8>) { fatalError("unavailable") }

@available(*, unavailable, message: "Use setLineDash(self:phase:lengths:)")
@_silgen_name("$s12CoreGraphics20CGContextSetLineDashyySo0C3RefaSg_AA7CGFloatVSPyAGGSitF")
public func __obsolete_CGContextSetLineDash(_ c: CGContext?, _ phase: CGFloat, _ lengths: UnsafePointer<CGFloat>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use move(to:) instead")
@_silgen_name("$s12CoreGraphics20CGContextMoveToPointyySo0C3RefaSg_AA7CGFloatVAGtF")
public func __obsolete_CGContextMoveToPoint(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addLine(to:) instead")
@_silgen_name("$s12CoreGraphics23CGContextAddLineToPointyySo0C3RefaSg_AA7CGFloatVAGtF")
public func __obsolete_CGContextAddLineToPoint(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addCurve(to:control1:control2:) instead")
@_silgen_name("$s12CoreGraphics24CGContextAddCurveToPointyySo0C3RefaSg_AA7CGFloatVA5GtF")
public func __obsolete_CGContextAddCurveToPoint(_ c: CGContext?, _ cp1x: CGFloat, _ cp1y: CGFloat, _ cp2x: CGFloat, _ cp2y: CGFloat, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addQuadCurve(to:control:)")
@_silgen_name("$s12CoreGraphics28CGContextAddQuadCurveToPointyySo0C3RefaSg_AA7CGFloatVA3GtF")
public func __obsolete_CGContextAddQuadCurveToPoint(_ c: CGContext?, _ cpx: CGFloat, _ cpy: CGFloat, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addRects(_:)")
@_silgen_name("$s12CoreGraphics17CGContextAddRectsyySo0C3RefaSg_SPySo6CGRectVGSitF")
public func __obsolete_CGContextAddRects(_ c: CGContext?, _ rects: UnsafePointer<CGRect>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addLines(between:)")
@_silgen_name("$s12CoreGraphics17CGContextAddLinesyySo0C3RefaSg_SPySo7CGPointVGSitF")
public func __obsolete_CGContextAddLines(_ c: CGContext?, _ points: UnsafePointer<CGPoint>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addArc(center:radius:startAngle:endAngle:clockwise:)")
@_silgen_name("$s12CoreGraphics15CGContextAddArcyySo0C3RefaSg_AA7CGFloatVA4Gs5Int32VtF")
public func __obsolete_CGContextAddArc(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat, _ radius: CGFloat, _ startAngle: CGFloat, _ endAngle: CGFloat, _ clockwise: Int32) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addArc(self:x1:y1:x2:y2:radius:)")
@_silgen_name("$s12CoreGraphics22CGContextAddArcToPointyySo0C3RefaSg_AA7CGFloatVA4GtF")
public func __obsolete_CGContextAddArcToPoint(_ c: CGContext?, _ x1: CGFloat, _ y1: CGFloat, _ x2: CGFloat, _ y2: CGFloat, _ radius: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use fill(self:_:count:)")
@_silgen_name("$s12CoreGraphics18CGContextFillRectsyySo0C3RefaSg_SPySo6CGRectVGSitF")
public func __obsolete_CGContextFillRects(_ c: CGContext?, _ rects: UnsafePointer<CGRect>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use strokeLineSegments(self:between:count:)")
@_silgen_name("$s12CoreGraphics27CGContextStrokeLineSegmentsyySo0C3RefaSg_SPySo7CGPointVGSitF")
public func __obsolete_CGContextStrokeLineSegments(_ c: CGContext?, _ points: UnsafePointer<CGPoint>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use clip(to:)")
@_silgen_name("$s12CoreGraphics20CGContextClipToRectsyySo0C3RefaSg_SPySo6CGRectVGSitF")
public func __obsolete_CGContextClipToRects(_ c: CGContext?, _ rects: UnsafePointer<CGRect>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use draw(_:in:)")
@_silgen_name("$s12CoreGraphics18CGContextDrawImageyySo0C3RefaSg_So6CGRectVSo07CGImageF0aSgtF")
public func __obsolete_CGContextDrawImage(_ c: CGContext?, _ rect: CGRect, _ image: CGImage?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use draw(_:in:byTiling:)")
@_silgen_name("$s12CoreGraphics23CGContextDrawTiledImageyySo0C3RefaSg_So6CGRectVSo07CGImageG0aSgtF")
public func __obsolete_CGContextDrawTiledImage(_ c: CGContext?, _ rect: CGRect, _ image: CGImage?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use draw(_:in:by:options:)")
@_silgen_name("$s12CoreGraphics37CGContextDrawImageApplyingToneMapping___8applying7optionsSbSo0C3RefaSg_So6CGRectVSo07CGImageK0aSgSo06CGToneH0VSo012CFDictionaryK0aSgtF")
public func __obsolete_CGContextDrawImageApplyingToneMapping(_ c: CGContext?, _ rect: CGRect, _ image: CGImage?, applying: CGToneMapping, options: CFDictionary?) -> Bool { fatalError("unavailable") }

@available(*, unavailable, renamed: "getter:CGContext.textPosition(self:)")
@_silgen_name("$s12CoreGraphics24CGContextGetTextPositionySo7CGPointVSo0C3RefaSgF")
public func __obsolete_CGContextGetTextPosition(_ c: CGContext?) -> CGPoint { fatalError("unavailable") }

@available(*, unavailable, message: "Use var textPosition")
@_silgen_name("$s12CoreGraphics24CGContextSetTextPositionyySo0C3RefaSg_AA7CGFloatVAGtF")
public func __obsolete_CGContextSetTextPosition(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use showGlyphs(_:at:)")
@_silgen_name("$s12CoreGraphics30CGContextShowGlyphsAtPositionsyySo0C3RefaSg_SPys6UInt16VGSPySo7CGPointVGSitF")
public func __obsolete_CGContextShowGlyphsAtPositions(_ c: CGContext?, _ glyphs: UnsafePointer<CGGlyph>, _ Lpositions: UnsafePointer<CGPoint>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, renamed: "CGContext.fillPath(self:)")
@_silgen_name("$s12CoreGraphics17CGContextFillPathyySo0C3RefaSgF")
public func __obsolete_CGContextFillPath(_ c: CGContext?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use fillPath(using:)")
@_silgen_name("$s12CoreGraphics19CGContextEOFillPathyySo0C3RefaSgF")
public func __obsolete_CGContextEOFillPath(_ c: CGContext?) { fatalError("unavailable") }

@available(*, unavailable, renamed: "CGContext.clip(self:)")
@_silgen_name("$s12CoreGraphics13CGContextClipyySo0C3RefaSgF")
public func __obsolete_CGContextClip(_ c: CGContext?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use clip(using:)")
@_silgen_name("$s12CoreGraphics15CGContextEOClipyySo0C3RefaSgF")
public func __obsolete_CGContextEOClip(_ c: CGContext?) { fatalError("unavailable") }

@available(*, unavailable, renamed: "CGGetLastMouseDelta")
@_silgen_name("$s12CoreGraphics19CGGetLastMouseDeltayySpys5Int32VGSg_AFtF")
public func __obsolete_CGGetLastMouseDelta(_ deltaX: UnsafeMutablePointer<Int32>?, _ deltaY: UnsafeMutablePointer<Int32>?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use divided(atDistance:from:)")
@_silgen_name("$s12CoreGraphics12CGRectDivideyySo0C0V_SpyADGAeA7CGFloatVSo0C4EdgeVtF")
public func __obsolete_CGRectDivide(_ rect: CGRect, _ slice: UnsafeMutablePointer<CGRect>, _ remainder: UnsafeMutablePointer<CGRect>, _ amount: CGFloat, _ edge: CGRectEdge) { fatalError("unavailable") }

@available(*, unavailable, message: "Use CGPoint.init(dictionaryRepresentation:)")
@_silgen_name("$s12CoreGraphics39CGPointMakeWithDictionaryRepresentationySbSo15CFDictionaryRefaSg_SpySo0C0VGtF")
public func __obsolete_CGPointMakeWithDictionaryRepresentation(_ dict: CFDictionary?, _ point: UnsafeMutablePointer<CGPoint>) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "Use CGSize.init(dictionaryRepresentation:)")
@_silgen_name("$s12CoreGraphics38CGSizeMakeWithDictionaryRepresentationySbSo15CFDictionaryRefaSg_SpySo0C0VGtF")
public func __obsolete_CGSizeMakeWithDictionaryRepresentation(_ dict: CFDictionary?, _ size: UnsafeMutablePointer<CGSize>) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "Use CGRect.init(dictionaryRepresentation:)")
@_silgen_name("$s12CoreGraphics38CGRectMakeWithDictionaryRepresentationySbSo15CFDictionaryRefaSg_SpySo0C0VGtF")
public func __obsolete_CGRectMakeWithDictionaryRepresentation(_ dict: CFDictionary?, _ rect: UnsafeMutablePointer<CGRect>) -> Bool { fatalError("unavailable") }

@available(*, unavailable, renamed: "CGImage.copy(self:maskingColorComponents:)")
@_silgen_name("$s12CoreGraphics30CGImageCreateWithMaskingColorsySo0C3RefaSgAE_SPyAA7CGFloatVGtF")
public func __obsolete_CGImageCreateWithMaskingColors(_ image: CGImage?, _ components: UnsafePointer<CGFloat>) -> CGImage? { fatalError("unavailable") }

@available(*, unavailable, message: "Use draw(_:in:)")
@_silgen_name("$s12CoreGraphics24CGContextDrawLayerInRectyySo0C3RefaSg_So6CGRectVSo07CGLayerH0aSgtF")
public func __obsolete_CGContextDrawLayerInRect(_ context: CGContext?, _ rect: CGRect, _ layer: CGLayer?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use draw(_:at:)")
@_silgen_name("$s12CoreGraphics25CGContextDrawLayerAtPointyySo0C3RefaSg_So7CGPointVSo07CGLayerH0aSgtF")
public func __obsolete_CGContextDrawLayerAtPoint(_ context: CGContext?, _ point: CGPoint, _ layer: CGLayer?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use copy(byDashingWithPhase:lengths:transform:)")
@_silgen_name("$s12CoreGraphics29CGPathCreateCopyByDashingPathySo0C3RefaSgAE_SPySo17CGAffineTransformVGAA7CGFloatVSPyAJGSitF")
public func __obsolete_CGPathCreateCopyByDashingPath(_ path: CGPath?, _ transform: UnsafePointer<CGAffineTransform>, _ phase: CGFloat, _ lengths: UnsafePointer<CGFloat>, _ count: Int) -> CGPath? { fatalError("unavailable") }

@available(*, unavailable, message: "Use copy(byStroking:lineWidth:lineCap:lineJoin:miterLimit:transform:)")
@_silgen_name("$s12CoreGraphics30CGPathCreateCopyByStrokingPathySo0C3RefaSgAE_SPySo17CGAffineTransformVGAA7CGFloatVSo9CGLineCapVSo0M4JoinVAJtF")
public func __obsolete_CGPathCreateCopyByStrokingPath(_ path: CGPath?, _ transform: UnsafePointer<CGAffineTransform>, _ lineWidth: CGFloat, _ lineCap: CGLineCap, _ lineJoin: CGLineJoin, _ miterLimit: CGFloat) -> CGPath? { fatalError("unavailable") }

@available(*, unavailable, message: "Use == instead")
@_silgen_name("$s12CoreGraphics17CGPathEqualToPathySbSo0C3RefaSg_AEtF")
public func __obsolete_CGPathEqualToPath(_ path1: CGPath?, _ path2: CGPath?) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "Use move(to:transform:)")
@_silgen_name("$s12CoreGraphics17CGPathMoveToPointyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGAA7CGFloatVAJtF")
public func __obsolete_CGPathMoveToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addLine(to:transform:)")
@_silgen_name("$s12CoreGraphics20CGPathAddLineToPointyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGAA7CGFloatVAJtF")
public func __obsolete_CGPathAddLineToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addCurve(to:control1:control2:transform:)")
@_silgen_name("$s12CoreGraphics21CGPathAddCurveToPointyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGAA7CGFloatVA5JtF")
public func __obsolete_CGPathAddCurveToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ cp1x: CGFloat, _ cp1y: CGFloat, _ cp2x: CGFloat, _ cp2y: CGFloat, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addQuadCurve(to:control:transform:)")
@_silgen_name("$s12CoreGraphics25CGPathAddQuadCurveToPointyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGAA7CGFloatVA3JtF")
public func __obsolete_CGPathAddQuadCurveToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ cpx: CGFloat, _ cpy: CGFloat, _ x: CGFloat, _ y: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addRect(_:transform:)")
@_silgen_name("$s12CoreGraphics13CGPathAddRectyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGSo6CGRectVtF")
public func __obsolete_CGPathAddRect(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ rect: CGRect) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addRects(_:transform:)")
@_silgen_name("$s12CoreGraphics14CGPathAddRectsyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGSPySo6CGRectVGSitF")
public func __obsolete_CGPathAddRects(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ rects: UnsafePointer<CGRect>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addLines(between:transform:)")
@_silgen_name("$s12CoreGraphics14CGPathAddLinesyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGSPySo7CGPointVGSitF")
public func __obsolete_CGPathAddLines(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ points: UnsafePointer<CGPoint>, _ count: Int) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addEllipse(rect:transform:)")
@_silgen_name("$s12CoreGraphics22CGPathAddEllipseInRectyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGSo6CGRectVtF")
public func __obsolete_CGPathAddEllipseInRect(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ rect: CGRect) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addRelativeArc(center:radius:startAngle:delta:transform:)")
@_silgen_name("$s12CoreGraphics20CGPathAddRelativeArcyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGAA7CGFloatVA4JtF")
public func __obsolete_CGPathAddRelativeArc(_ path: CGMutablePath?, _ matrix: UnsafePointer<CGAffineTransform>, _ x: CGFloat, _ y: CGFloat, _ radius: CGFloat, _ startAngle: CGFloat, _ delta: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addArc(center:radius:startAngle:endAngle:clockwise:transform:)")
@_silgen_name("$s12CoreGraphics12CGPathAddArcyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGAA7CGFloatVA4JSbtF")
public func __obsolete_CGPathAddArc(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x: CGFloat, _ y: CGFloat, _ radius: CGFloat, _ startAngle: CGFloat, _ endAngle: CGFloat, _ clockwise: Bool) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addArc(tangent1End:tangent2End:radius:transform:)")
@_silgen_name("$s12CoreGraphics19CGPathAddArcToPointyySo16CGMutablePathRefaSg_SPySo17CGAffineTransformVGAA7CGFloatVA4JtF")
public func __obsolete_CGPathAddArcToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x1: CGFloat, _ y1: CGFloat, _ x2: CGFloat, _ y2: CGFloat, _ radius: CGFloat) { fatalError("unavailable") }

@available(*, unavailable, message: "Use addPath(_:transform:)")
@_silgen_name("$s12CoreGraphics13CGPathAddPathyySo09CGMutableE3RefaSg_SPySo17CGAffineTransformVGSo0cG0aSgtF")
public func __obsolete_CGPathAddPath(_ path1: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ path2: CGPath?) { fatalError("unavailable") }

@available(*, unavailable, message: "Use CGColor.white")
public var kCGColorWhite: CFString { fatalError("unavailable") }

@available(*, unavailable, message: "Use CGColor.black")
public var kCGColorBlack: CFString { fatalError("unavailable") }

@available(*, unavailable, message: "Use CGColor.clear")
public var kCGColorClear: CFString { fatalError("unavailable") }

@available(*, unavailable, renamed: "CGFloat.leastNormalMagnitude")
public var CGFLOAT_MIN: CGFloat { fatalError("unavailable") }

@available(*, unavailable, renamed: "CGFloat.greatestFiniteMagnitude")
public var CGFLOAT_MAX: CGFloat { fatalError("unavailable") }

@available(*, unavailable, message: "use the isNormal property.")
@_silgen_name("$s12CoreGraphics8isnormalySbAA7CGFloatVF")
public func __obsolete_isnormal(_ value: CGFloat) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "use the isFinite property.")
@_silgen_name("$s12CoreGraphics8isfiniteySbAA7CGFloatVF")
public func __obsolete_isfinite(_ value: CGFloat) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "use the isInfinite property.")
@_silgen_name("$s12CoreGraphics5isinfySbAA7CGFloatVF")
public func __obsolete_isinf(_ value: CGFloat) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "use the isNaN property.")
@_silgen_name("$s12CoreGraphics5isnanySbAA7CGFloatVF")
public func __obsolete_isnan(_ value: CGFloat) -> Bool { fatalError("unavailable") }

@available(*, unavailable, message: "use the sign property.")
@_silgen_name("$s12CoreGraphics7signbitySiAA7CGFloatVF")
public func __obsolete_signbit(_ value: CGFloat) -> Int { fatalError("unavailable") }

@available(*, unavailable, message: "use the floatingPointClass property.")
@_transparent public func fpclassify(_ x: CGFloat) -> Int { fatalError("unavailable") }

@available(*, unavailable, message: "Use truncatingRemainder instead")
@_transparent public func % (lhs: CGFloat, rhs: CGFloat) -> CGFloat { fatalError("% is not available.") }

@available(*, unavailable, message: "Use formTruncatingRemainder instead")
@_transparent public func %= (lhs: inout CGFloat, rhs: CGFloat) { fatalError("%= is not available.") }

extension CGFloat {
  @available(*, unavailable, renamed: "leastNormalMagnitude")
  public static var min: CGFloat { fatalError("unavailable") }
  @available(*, unavailable, renamed: "greatestFiniteMagnitude")
  public static var max: CGFloat { fatalError("unavailable") }
}
