#pragma once

#include <archimedes/Ref.h>
#include <archimedes/ecs/Domain.h>

namespace arch::ecs {

class GlobalDomain {
    inline static Ref<Domain> _domain;

    public:

    static void initialize();
    static Ref<Domain>& get();
    static void shutdown();

};

}
