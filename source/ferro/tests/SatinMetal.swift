// swift source/ferro/tests/SatinMetal.swift APP_QA_TEMOIN APP_QA_CANDIDAT DOSSIER_NEUF
// Les deux apps doivent contenir le même banc QA hors écran (8222b62).
import Foundation
import ImageIO
import CoreGraphics

let args = CommandLine.arguments
precondition(args.count == 4)
let root = URL(fileURLWithPath: args[3], isDirectory: true)
var size: CGSize?
func capture(_ app: String, _ path: String, _ tick: Int, _ confort: Bool, _ dalle: Bool) throws -> [UInt8] {
    let dir = root.appendingPathComponent(path)
    try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: false)
    let p = Process()
    let exe = URL(fileURLWithPath: app, isDirectory: true).standardizedFileURL
        .appendingPathComponent("Contents/MacOS/Ricochey")
    let binary = try Data(contentsOf: exe, options: .mappedIfSafe)
    for marker in ["RICOCHEY_QA_HORS_ECRAN", "RICOCHEY_QA_SAS_PHASE", "RICOCHEY_QA_SAS_CONFORT"] {
        guard binary.range(of: Data(marker.utf8)) != nil else {
            print("Banc QA hors écran manquant dans \(exe.path)")
            exit(2)
        }
    }
    p.executableURL = exe
    p.arguments = ["--essai"]
    var env = ProcessInfo.processInfo.environment.filter { !$0.key.hasPrefix("RICOCHEY_") }
    env["RICOCHEY_QA_HORS_ECRAN"] = "1"
    env["RICOCHEY_QA_POSE"] = "trame-amiga"
    env["RICOCHEY_QA_SAS_PHASE"] = String(Double(tick)/120)
    env["RICOCHEY_CAPTURES"] = dir.path
    if confort { env["RICOCHEY_QA_SAS_CONFORT"] = "1" }
    if dalle { env["RICOCHEY_QA_SAS_NORMAL"] = "1" }
    p.environment = env
    let pipe = Pipe()
    p.standardOutput = pipe
    try p.run()
    let data = pipe.fileHandleForReading.readDataToEndOfFile()
    p.waitUntilExit()
    try data.write(to: dir.appendingPathComponent("rendu.log"))
    let log = String(decoding: data, as: UTF8.self)
    print(log)
    precondition(p.terminationStatus == 0 && log.contains("QA HORS ÉCRAN"))
    precondition(log.contains(dalle ? "l02_g00" : "l03_g01"))
    let hauteur = dalle ? "361.00" : tick == 95 ? "318.00" : "178.08"
    precondition(log.contains("x\(hauteur) confort=\(confort ? 1 : 0) muet=1"))
    let source = CGImageSourceCreateWithURL(dir.appendingPathComponent("Pose-Unreal.png") as CFURL, nil)!
    let image = CGImageSourceCreateImageAtIndex(source, 0, nil)!
    let w = image.width, h = image.height
    precondition((w == 1912 && h == 880) || (w == 956 && h == 440))
    if size == nil { size = CGSize(width: w, height: h) }
    precondition(size == CGSize(width: w, height: h))
    var pixels = [UInt8](repeating: 0, count: w*h*4)
    pixels.withUnsafeMutableBytes { bytes in
        let ctx = CGContext(data: bytes.baseAddress, width: w, height: h, bitsPerComponent: 8,
                            bytesPerRow: w*4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        ctx.draw(image, in: CGRect(x: 0, y: 0, width: w, height: h))
    }
    return pixels
}
try FileManager.default.createDirectory(at: root, withIntermediateDirectories: false)
for (name, tick, confort, dalle) in [("ouverte",95,false,false),("retrecie",443,false,false),
    ("normal",95,false,true),("confort",95,true,false),("confort-retrecie",443,true,false)] {
    let a = try capture(args[1], name+"-temoin", tick, confort, dalle)
    let b = try capture(args[2], name+"-candidat", tick, confort, dalle)
    var changed = 0, strong = 0
    for i in stride(from: 0, to: a.count, by: 4) {
        let diff = (0..<3).map { abs(Int(a[i+$0])-Int(b[i+$0])) }.max()!
        if diff > 0 { changed += 1 }
        if diff >= 8 { strong += 1 }
    }
    print("\(name) : \(changed) pixels modifiés, dont \(strong) à 8/255 ou plus")
    precondition(confort || dalle ? a == b : strong > 250)
}
