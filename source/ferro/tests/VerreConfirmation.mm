#include "../VerreConfirmation.hpp"
#include <initializer_list>
#include <cassert>
#include <cstdio>
int main(){
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        for(bool sobre:{false,true}){
            for(NSString* detail in @[@"Le point de reprise actuel sera remplacé.",
                                 @"Your completed Journey will be archived. Your older Journey is not changed.",
                                 @"Se archivará el viaje terminado. Tu viaje anterior no cambiará."]){
                auto al=verreui::confirmation(@"Voyage",detail,@"Annuler",@"Recommencer",sobre);
                assert(al.buttons.count==2&&[al.buttons.firstObject.keyEquivalent isEqualToString:@"\r"]);
                assert(al.buttons.lastObject.keyEquivalent.length==0);
                auto verre=al.accessoryView;
                assert(verre&&verre.frame.size.width==260&&verre.frame.size.height>46);
                assert(!al.window.visible&&!NSApp.active);
                printf("Verre %s, hauteur %.0f, Annuler par défaut, aucune présentation.\n",
                       NSStringFromClass(verre.class).UTF8String,verre.frame.size.height);
            }
        }
    }
}
