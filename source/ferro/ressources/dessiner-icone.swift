// Géométrie originale FERRO. Génère des PNG CMYK-free, transparents, en sRGB.
// Usage : swift dessiner-icone.swift dossier-des-PNG
import Foundation
import CoreGraphics
import ImageIO
import UniformTypeIdentifiers

let srgb = CGColorSpace(name: CGColorSpace.sRGB)!
func ink(_ n: UInt32, _ alpha: CGFloat = 1) -> CGColor {
    CGColor(srgbRed: CGFloat(n >> 16 & 255) / 255, green: CGFloat(n >> 8 & 255) / 255,
            blue: CGFloat(n & 255) / 255, alpha: alpha)
}
func point(_ x: CGFloat,_ y: CGFloat) -> CGPoint { CGPoint(x:x,y:y) }
func shape(_ p: [CGPoint]) -> CGPath {
    let a = CGMutablePath(); a.addLines(between:p); a.closeSubpath(); return a
}
func fill(_ c: CGContext,_ p: CGPath,_ color: CGColor) { c.addPath(p); c.setFillColor(color); c.fillPath() }
func line(_ c: CGContext,_ pts: [CGPoint],_ color: CGColor,_ width: CGFloat) {
    c.beginPath(); c.addLines(between:pts); c.setStrokeColor(color); c.setLineWidth(width)
    c.setLineCap(.round); c.setLineJoin(.round); c.strokePath()
}
func g(_ stops: [CGColor],_ positions: [CGFloat]? = nil) -> CGGradient {
    CGGradient(colorsSpace:srgb,colors:stops as CFArray,locations:positions)!
}
func linear(_ c: CGContext,_ stops: [CGColor],_ a: CGPoint,_ b: CGPoint,_ positions: [CGFloat]? = nil) {
    c.drawLinearGradient(g(stops,positions), start:a,end:b,options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
}
func radial(_ c: CGContext,_ stops: [CGColor],_ a: CGPoint,_ b: CGPoint,_ radius: CGFloat) {
    c.drawRadialGradient(g(stops),startCenter:a,startRadius:0,endCenter:b,endRadius:radius,options:[])
}
func clip(_ c: CGContext,_ p: CGPath,_ body: () -> Void) {
    c.saveGState(); c.addPath(p); c.clip(); body(); c.restoreGState()
}
let tailles=[16,24,32,48,64,96,128,256,512,1024]
let dossier=URL(fileURLWithPath:CommandLine.arguments[1],isDirectory:true)
try FileManager.default.createDirectory(at:dossier,withIntermediateDirectories:true)
for n in tailles {
    let c=CGContext(data:nil,width:n,height:n,bitsPerComponent:8,bytesPerRow:4*n,space:srgb,
                    bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
    c.translateBy(x:0,y:CGFloat(n)); c.scaleBy(x:CGFloat(n)/1024,y:-CGFloat(n)/1024)
    c.setAllowsAntialiasing(true); c.setShouldAntialias(true)
    let compact=n<=32, fin=n>=96
    let bord=CGPath(roundedRect:CGRect(x:72,y:72,width:880,height:880),cornerWidth:185,cornerHeight:185,transform:nil)
    if n>=48 {
        c.saveGState()
        c.setShadow(offset:CGSize(width:0,height:CGFloat(n)*0.012),blur:CGFloat(n)*0.037,color:ink(0x00040e,0.63))
        fill(c,bord,ink(0x060b16));c.restoreGState()
    }
    clip(c,bord) {
        linear(c,[ink(0x344c68),ink(0x0b1628),ink(0x050a18),ink(0x172b46)],point(88,65),point(827,955),
               [0,0.28,0.84,1])
        let corps=CGPath(roundedRect:CGRect(x:96,y:96,width:832,height:832),cornerWidth:162,cornerHeight:162,transform:nil)
        clip(c,corps){
            linear(c,[ink(0x183f59),ink(0x0b192c),ink(0x1e1837),ink(0x090b1c)],point(70,170),point(963,881),[0,0.4,0.78,1])
            let plafond=shape([point(56,73),point(957,73),point(697,365),point(352,365)])
            clip(c,plafond){linear(c,[ink(0x325670),ink(0x111f38),ink(0x14203d)],point(530,82),point(530,380))}
            let gauche=shape([point(60,79),point(352,365),point(352,586),point(60,949)])
            clip(c,gauche){linear(c,[ink(0x28657a),ink(0x112a42),ink(0x0e1a31)],point(98,513),point(363,513))}
            let droite=shape([point(951,80),point(697,365),point(697,586),point(949,950)])
            clip(c,droite){linear(c,[ink(0x251d39),ink(0x4b244d),ink(0x18152c)],point(705,523),point(949,523))}
            let sol=shape([point(60,949),point(352,586),point(697,586),point(952,949)])
            clip(c,sol){linear(c,[ink(0x050e22),ink(0x124155),ink(0x276077)],point(512,575),point(512,950))}
            radial(c,[ink(0x168698,0.31),ink(0x092331,0.04),ink(0x092331,0)],point(490,508),point(490,508),480)
            let fuite=point(516,467)
            func rail(_ x: CGFloat,_ y: CGFloat,_ d: CGFloat) -> CGPoint {
                point(x+(fuite.x-x)*d,y+(fuite.y-y)*d)
            }
            if !compact{
                for x in [188,294,416,607,724,834] as [CGFloat] {
                    line(c,[point(x,941),rail(x,941,0.78)],ink(0x4bb1bd,0.22),3)
                }
                line(c,[point(103,846),point(906,846)],ink(0x41b9d1,0.26),5)
                line(c,[point(154,771),point(860,771)],ink(0x41b9d1,0.19),4)
            }
            let distances: [CGFloat]=compact ? [0.08,0.43] : [0.08,0.26,0.43,0.57]
            for (i,d) in distances.enumerated(){
                let a=rail(159,157,d), b=rail(865,157,d), z=rail(865,830,d), q=rail(159,830,d)
                let poids=(compact ? 35.0 : 17.0)-CGFloat(i)*(compact ? 9.0 : 2.4)
                let n = CGFloat(i)
                if !compact{
                    line(c,[q,a,b,z,q],ink(0x02060d,0.85),poids+18)
                    line(c,[point(a.x+6,a.y+7),point(b.x-6,b.y+7),point(z.x-6,z.y-6)],ink(0x56628d,0.42),4)
                }
                line(c,[q,a,b],ink(0x42ebf8,0.97-0.12*n),poids)
                line(c,[b,z,q],ink(0xee65bb,0.87-0.13*n),poids*0.79)
                if fin && i<2 {
                    line(c,[point(a.x+36,a.y),point(a.x+95,a.y)],ink(0xbcffff),6)
                    line(c,[point(z.x-54,z.y),point(z.x-16,z.y)],ink(0xffafde),5)
                }
            }
            let halo=CGPath(ellipseIn:CGRect(x:228,y:291,width:585,height:531),transform:nil)
            clip(c,halo){
                radial(c,[ink(0x55ffe9,0.54),ink(0x3ebfd5,0.27),ink(0x09a9fd,0)],point(521,565),point(521,565),292)
            }
            if fin {
                for (i,p) in [point(278,665),point(758,452),point(698,363),point(359,397),point(231,580),point(786,705)].enumerated(){
                    let r: CGFloat=i%3==0 ? 6 : 3.5
                    c.setFillColor(ink(i%2==0 ? 0x85eaff : 0xe9a7df,0.86))
                    c.fillEllipse(in:CGRect(x:p.x-r,y:p.y-r,width:2*r,height:2*r))
                }
            }
            let s=CGPath(ellipseIn:CGRect(x:298,y:347,width:428,height:428),transform:nil)
            fill(c,s,ink(0x081020))
            let lumen=CGPath(ellipseIn:CGRect(x:303,y:352,width:418,height:418),transform:nil)
            clip(c,lumen) {
                linear(c,[ink(0x5ca7c5),ink(0xedffff),ink(0x47798b),ink(0x101a37),
                          ink(0x3ee0e0),ink(0x1a506c),ink(0xdce9ed),ink(0x28354e)],
                       point(386,356),point(603,795),[0,0.22,0.33,0.47,0.54,0.67,0.87,1])
                radial(c,[ink(0xeafffb,0.65),ink(0x72d9f6,0.18),ink(0x1edcf4,0)],point(424,445),point(473,465),257)
                let bas=CGMutablePath(); bas.move(to:point(309,621))
                bas.addQuadCurve(to:point(717,573),control:point(471,551))
                bas.addQuadCurve(to:point(675,662),control:point(721,615))
                bas.addQuadCurve(to:point(331,697),control:point(490,635));bas.closeSubpath()
                fill(c,bas,ink(0x142240,0.47))
                let lune=CGMutablePath(); lune.move(to:point(323,569))
                lune.addQuadCurve(to:point(583,399),control:point(393,416))
                lune.addQuadCurve(to:point(630,427),control:point(614,405))
                lune.addQuadCurve(to:point(323,569),control:point(462,451));lune.closeSubpath()
                fill(c,lune,ink(0xffffff,0.71))
                if fin{
                    let spec=CGPath(ellipseIn:CGRect(x:386,y:427,width:70,height:32),transform:nil)
                    fill(c,spec,ink(0xfaffff,0.91))
                }
            }
            c.addPath(lumen);c.setStrokeColor(ink(0xa6f7fc,0.85));c.setLineWidth(compact ? 17 : 9);c.strokePath()
            if !compact{
                let contre=CGMutablePath(); contre.move(to:point(681,611))
                contre.addQuadCurve(to:point(418,730),control:point(621,766))
                c.addPath(contre);c.setStrokeColor(ink(0xf493d1,0.84));c.setLineWidth(8);c.setLineCap(.round);c.strokePath()
            }
        }
        let jonc=CGPath(roundedRect:CGRect(x:82,y:82,width:860,height:860),cornerWidth:174,cornerHeight:174,transform:nil)
        c.addPath(jonc);c.setLineWidth(compact ? 15 : 9);c.setStrokeColor(ink(0x5ba2b4,0.76));c.strokePath()
    }
    let sortie=dossier.appendingPathComponent(String(n)+".png")
    let png=CGImageDestinationCreateWithURL(sortie as CFURL,UTType.png.identifier as CFString,1,nil)!
    CGImageDestinationAddImage(png,c.makeImage()!,nil); precondition(CGImageDestinationFinalize(png))
}
