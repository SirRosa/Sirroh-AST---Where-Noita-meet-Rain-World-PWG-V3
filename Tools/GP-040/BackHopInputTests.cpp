#include "Traversal/NativeAstBackHopInput.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <initializer_list>
#include <limits>

int main() {
    using pwg::traversal::NativeAstBackHopIntent;
    for(double Sign : {-1.,1.}) {
        assert(NativeAstBackHopIntent(Sign,Sign*90.,true));
        assert(NativeAstBackHopIntent(Sign,Sign*89.9995,true));
        assert(!NativeAstBackHopIntent(Sign,Sign*89.99,true));
        assert(!NativeAstBackHopIntent(-Sign,Sign*90.,true));
        assert(!NativeAstBackHopIntent(Sign*.25,Sign*90.,true));
        assert(!NativeAstBackHopIntent(0.,Sign*90.,true));
        assert(!NativeAstBackHopIntent(Sign,Sign*90.,false));
        assert(NativeAstBackHopIntent(Sign,Sign*91.,false));
    }
    assert(!NativeAstBackHopIntent(1.,std::numeric_limits<double>::quiet_NaN(),true));
    assert(!NativeAstBackHopIntent(std::numeric_limits<double>::infinity(),90.,true));
}
