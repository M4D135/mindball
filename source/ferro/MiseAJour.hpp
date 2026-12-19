#pragma once
#import <Cocoa/Cocoa.h>

namespace miseajour {
// Aucun accès réseau au démarrage : ouverture seulement sur commande explicite.
void ouvrir(NSWindow* fenetre, int langue);
}
