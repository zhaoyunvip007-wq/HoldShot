#import <AppKit/AppKit.h>
#include "ui.h"
struct Canvas{
    NSImage* appIcon;
    NSColor* col(int c){return [NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:1];}
    void logo(int x,int y,int n){[appIcon drawInRect:NSMakeRect(x,y,n,n) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];}
    void line(float a,float b,float x,float y,float width,int color){
        [col(color) setStroke];NSBezierPath *p=[NSBezierPath bezierPath];[p setLineWidth:width];[p setLineCapStyle:NSLineCapStyleRound];
        [p moveToPoint:NSMakePoint(a,b)];[p lineToPoint:NSMakePoint(x,y)];[p stroke];
    }
    void box(float x,float y,float w,float h,float r,int color){
        [col(color) setFill];[[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r] fill];
    }
    void label(int x,int cy,int w,const wstring& val,int size,int color,int align,bool bold){
        NSString* str=[[NSString alloc] initWithBytes:val.data() length:val.size()*sizeof(wchar_t) encoding:NSUTF32LittleEndianStringEncoding];
        NSDictionary *style=@{NSFontAttributeName:[NSFont systemFontOfSize:size weight:bold?NSFontWeightSemibold:NSFontWeightRegular],NSForegroundColorAttributeName:col(color)};
        NSSize extent=[str sizeWithAttributes:style];
        if(extent.width>w+1)NSLog(@"Overflow %@, %g / %d",str,extent.width,w);
        [str drawAtPoint:NSMakePoint(x+(w-extent.width)*align/2.,cy-extent.height/2.) withAttributes:style];
    }
};
int main(int argc,char**argv){@autoreleasepool{
    [NSApplication sharedApplication];
    Canvas c; c.appIcon=[[NSImage alloc] initWithContentsOfFile:[NSString stringWithUTF8String:argv[1]]];
    for(int i=0;i<4;i++){
        english=i>=2;
        auto bmp=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:W*2 pixelsHigh:H*2 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        auto ctx=[NSGraphicsContext graphicsContextWithBitmapImageRep:bmp];[NSGraphicsContext setCurrentContext:ctx];
        CGContextScaleCTM(ctx.CGContext,2,2);CGContextTranslateCTM(ctx.CGContext,0,H);CGContextScaleCTM(ctx.CGContext,1,-1);
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:ctx.CGContext flipped:YES]];
        [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(0,0,W,H) xRadius:15 yRadius:15]addClip];
        ViewState s;s.help=(i%2)==1;scene(c,s);
        [[bmp representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"../preview%d.png",i] atomically:YES];
    }
}}
