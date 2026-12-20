#pragma once
#import <Cocoa/Cocoa.h>

// AppKit garde le rôle de la feuille, l'ordre de tabulation, VoiceOver et
// le choix sûr par défaut. Seule l'explication se glisse dans le verre.
namespace verreui {
inline NSAlert* confirmation(NSString* titre,NSString* explication,NSString* garder,
                             NSString* recommencer,bool sobre){
    auto al=[NSAlert new];
    al.messageText=titre;
    al.informativeText=@"";
    [al addButtonWithTitle:garder].keyEquivalent=@"\r";
    [al addButtonWithTitle:recommencer].keyEquivalent=@"";
    const CGFloat large=260, marge=16;
    auto texte=[NSTextField wrappingLabelWithString:explication];
    texte.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    texte.alignment=NSTextAlignmentCenter;
    texte.textColor=NSColor.labelColor;
    texte.maximumNumberOfLines=0;
    texte.preferredMaxLayoutWidth=large-2*marge;
    const auto hauteur=ceil([texte.cell cellSizeForBounds:NSMakeRect(0,0,large-2*marge,1000)].height)+2;
    texte.frame=NSMakeRect(marge,marge,large-2*marge,hauteur);
    const auto rect=NSMakeRect(0,0,large,hauteur+2*marge);
    auto contenu=[[NSView alloc] initWithFrame:rect];
    [contenu addSubview:texte];
    if(!sobre){
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
        if(@available(macOS 26.0,*)){
            auto verre=[[NSGlassEffectView alloc] initWithFrame:rect];
            verre.cornerRadius=19;
            verre.tintColor=[NSColor.systemTealColor colorWithAlphaComponent:.12];
            verre.contentView=contenu;
            al.accessoryView=verre;
            return al;
        }
#endif
        auto mat=[[NSVisualEffectView alloc] initWithFrame:rect];
        mat.material=NSVisualEffectMaterialHUDWindow;
        mat.blendingMode=NSVisualEffectBlendingModeWithinWindow;
        [mat addSubview:contenu];
        al.accessoryView=mat;
    }else{
        al.accessoryView=contenu;
    }
    auto plaque=al.accessoryView;
    plaque.wantsLayer=YES;
    plaque.layer.masksToBounds=YES;
    plaque.layer.cornerRadius=19;
    plaque.layer.borderWidth=1;
    plaque.layer.borderColor=[NSColor.systemTealColor colorWithAlphaComponent:.48].CGColor;
    if(sobre)plaque.layer.backgroundColor=NSColor.controlBackgroundColor.CGColor;
    return al;
}
}
