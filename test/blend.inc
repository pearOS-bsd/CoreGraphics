/* The 28 blend modes over premultiplied pixels: RGBA, gray and gray with alpha, on fully and partly covered pixels.  BSD-2-Clause. */
static void blend(void) {
    static unsigned char px[4 * 3 * 4], gp[4 * 3], ap[4 * 3 * 2];
    static const double dst[][4] = {{0, 0, 0, 0}, {1, 0.2, 0.6, 1}, {0.8, 0.4, 0.1, 0.5}, {0.3, 0.9, 0.5, 0.8}, {0.1, 0.1, 0.1, 1}, {0.95, 0.95, 0.9, 0.3}};
    static const double src[][4] = {{0, 1, 0, 0.25}, {0.7, 0.3, 0.9, 1}, {0.2, 0.6, 0.4, 0.6}, {1, 1, 1, 1}, {0, 0, 0, 1}, {0.5, 0.5, 0.5, 0.75}, {0.9, 0.1, 0.3, 0}};
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
    CGContextRef c = CGBitmapContextCreate(px, 4, 3, 8, 16, rgb, kCGImageAlphaPremultipliedLast);
    CGContextRef g = CGBitmapContextCreate(gp, 4, 3, 8, 4, gray, kCGImageAlphaNone);
    CGContextRef a = CGBitmapContextCreate(ap, 4, 3, 8, 8, gray, kCGImageAlphaPremultipliedLast);
    for (int m = 0; m < 28; m++)
        for (int s = 0; s < 7; s++)
            for (int d = 0; d < 6; d++) {
                CGContextRef k[3] = {c, g, a};
                for (int i = 0; i < 3; i++) {
                    CGContextSetBlendMode(k[i], kCGBlendModeCopy);
                    CGContextSetRGBFillColor(k[i], dst[d][0], dst[d][1], dst[d][2], dst[d][3]);
                    CGContextFillRect(k[i], (CGRect){{0, 0}, {4, 3}});
                    CGContextSetBlendMode(k[i], m);
                    CGContextSetRGBFillColor(k[i], src[s][0], src[s][1], src[s][2], src[s][3]);
                    CGContextFillRect(k[i], (CGRect){{0, 2}, {1, 1}});
                    CGContextFillRect(k[i], (CGRect){{1, 2}, {0.5, 1}});
                    CGContextFillRect(k[i], (CGRect){{2, 2}, {0.25, 1}});
                    CGContextFillRect(k[i], (CGRect){{3, 2.25}, {0.75, 0.75}});
                }
                printf("blend.%d.%d.%d ", m, s, d);
                for (int i = 0; i < 16; i++) printf("%02x", px[i]);
                printf(" g ");
                for (int i = 0; i < 4; i++) printf("%02x", gp[i]);
                printf(" ga ");
                for (int i = 0; i < 8; i++) printf("%02x", ap[i]);
                printf("\n");
            }
    /* a shadow is composited with the blend mode of the object that casts it */
    for (int m = 0; m < 28; m++)
        for (int d = 0; d < 12; d++) {
            CGContextRef k[3] = {c, g, a};
            for (int i = 0; i < 3; i++) {
                CGContextSaveGState(k[i]);
                CGContextSetBlendMode(k[i], kCGBlendModeCopy);
                CGContextSetRGBFillColor(k[i], dst[d % 6][0], dst[d % 6][1], dst[d % 6][2], dst[d % 6][3]);
                CGContextFillRect(k[i], (CGRect){{0, 0}, {4, 3}});
                CGContextSetBlendMode(k[i], m);
                CGColorRef sc = CGColorCreate(rgb, (CGFloat[]){0.2, 0.7, 0.4, 0.8});
                CGContextSetShadowWithColor(k[i], (CGSize){2, 0}, d < 6 ? 0 : 2, sc /* sharp and blurred */);
                CGColorRelease(sc);
                CGContextSetRGBFillColor(k[i], 0.9, 0.5, 0.2, 0.7);
                CGContextFillRect(k[i], (CGRect){{0, 2}, {1.5, 1}});
                CGContextRestoreGState(k[i]);
            }
            printf("blend.shadow.%d.%d ", m, d);
            for (int i = 0; i < 16; i++) printf("%02x", px[i]);
            printf(" g ");
            for (int i = 0; i < 4; i++) printf("%02x", gp[i]);
            printf(" ga ");
            for (int i = 0; i < 8; i++) printf("%02x", ap[i]);
            printf("\n");
        }
    CGContextRelease(c); CGContextRelease(g); CGContextRelease(a);
}
