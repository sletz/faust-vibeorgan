// The ten churches, generated from dsp/church_NN.dsp.
class dsp;
namespace faustorgan {
dsp *newChurch01();
dsp *newChurch02();
dsp *newChurch03();
dsp *newChurch04();
dsp *newChurch05();
dsp *newChurch06();
dsp *newChurch07();
dsp *newChurch08();
dsp *newChurch09();
dsp *newChurch10();
dsp *newChurch(int index) {
    switch (index) {
    case 1: return newChurch01();
    case 2: return newChurch02();
    case 3: return newChurch03();
    case 4: return newChurch04();
    case 5: return newChurch05();
    case 6: return newChurch06();
    case 7: return newChurch07();
    case 8: return newChurch08();
    case 9: return newChurch09();
    case 10: return newChurch10();
    default: return nullptr;
    }
}
}
