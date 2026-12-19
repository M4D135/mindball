// Seule dépendance audio Apple. AudioQueue effectue si nécessaire la conversion
// vers la fréquence du périphérique de sortie par défaut.
#import <AudioToolbox/AudioToolbox.h>
#include "Son.hpp"
#include <atomic>
#include <array>

namespace son {
namespace {
AudioQueueRef file = nullptr;
std::atomic_bool actif{false};
constexpr UInt32 trames = 256;
constexpr UInt32 octets = trames * 2 * sizeof(float);
std::array<uint64,3> marqueurs{};

void remplir(AudioQueueBufferRef tampon) {
    const uint64 phase=detail::melanger(static_cast<float*>(tampon->mAudioData),trames);
    *static_cast<uint64*>(tampon->mUserData)=phase;
    tampon->mAudioDataByteSize = octets;
}

void rappel(void*, AudioQueueRef sortie, AudioQueueBufferRef tampon) {
    if (!actif.load()) return;
    // Ce rappel rend un buffer terminé à l'application : publier son
    // dernier échantillon, jamais celui que l'on s'apprête à remettre en file.
    detail::publierPhaseJouee(*static_cast<uint64*>(tampon->mUserData));
    remplir(tampon);
    if (actif.load()) AudioQueueEnqueueBuffer(sortie,tampon,0,nullptr);
}
}

void fermer() {
    actif = false;
    if (file) {
        AudioQueueStop(file,true);
        AudioQueueDispose(file,true);
        file = nullptr;
    }
    detail::publierPhaseJouee(0);
    detail::arreter();
}

bool ouvrir() {
    if (file) return true;
    AudioStreamBasicDescription format{};
    format.mSampleRate = detail::frequence;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
    format.mFramesPerPacket = 1;
    format.mChannelsPerFrame = 2;
    format.mBitsPerChannel = 32;
    format.mBytesPerFrame = format.mBytesPerPacket = 2 * sizeof(float);
    if (AudioQueueNewOutput(&format,rappel,nullptr,nullptr,nullptr,0,&file)!=noErr) {
        file = nullptr;
        return false;
    }
    detail::demarrer();
    for (int n=0; n<3; ++n) {
        AudioQueueBufferRef tampon = nullptr;
        if (AudioQueueAllocateBuffer(file,octets,&tampon)!=noErr) {
            fermer();
            return false;
        }
        tampon->mUserData=&marqueurs[unsigned(n)];
        remplir(tampon);
        if (AudioQueueEnqueueBuffer(file,tampon,0,nullptr)!=noErr) {
            fermer();
            return false;
        }
    }
    actif = true;
    if (AudioQueueStart(file,nullptr)!=noErr) {
        fermer();
        return false;
    }
    return true;
}
} // namespace son
