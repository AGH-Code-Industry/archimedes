#include <archimedes/ecs/GlobalDomain.h>


namespace arch::ecs {


void GlobalDomain::initialize() {
    _domain = createRef<Domain>();
}

Ref<Domain>& GlobalDomain::get() {
    if (!_domain){
        initialize();
    }
    return _domain;
}

void GlobalDomain::shutdown() {
    _domain.reset();
}

}