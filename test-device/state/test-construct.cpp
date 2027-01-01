// SPDX-License-Identifier: GPL-3.0-or-later
// The objects of a state can lead back to each other in any order. A service and the callback of an
// arbiter therefore have to exist before what they refer to is read. tools/ci/run-source-checks.sh
// cuts both pieces of code out of the patched core and builds them with the small classes below.
#include <cassert>
#include <cstdio>
#include <memory>
#include <sstream>
#include <vector>
#include <boost/serialization/base_object.hpp>
#include <boost/serialization/shared_ptr.hpp>
#include <boost/serialization/vector.hpp>
#include "common/archives.h"
#include "common/construct.h"
#include "service-macro.inc"

namespace Kernel {
struct Object : std::enable_shared_from_this<Object> {
    virtual ~Object() = default;
    template <class Archive>
    void serialize(Archive&, const unsigned int) {}
};
template <class T>
std::shared_ptr<T> SharedFrom(T* raw) {
    return std::static_pointer_cast<T>(raw->shared_from_this());
}
struct SessionRequestHandler : std::enable_shared_from_this<SessionRequestHandler> {
    virtual ~SessionRequestHandler() = default;
    template <class Archive>
    void serialize(Archive&, const unsigned int) {}
};

enum class ThreadWakeupReason { Timeout };
struct Thread;
struct WaitObject {};
struct WakeupCallback {
    virtual ~WakeupCallback() = default;
    virtual void WakeUp(ThreadWakeupReason, std::shared_ptr<Thread>, std::shared_ptr<WaitObject>) = 0;
    template <class Archive>
    void serialize(Archive&, const unsigned int) {}
};
struct Thread final : Object {
    std::shared_ptr<WakeupCallback> wakeup_callback;
    std::shared_ptr<SessionRequestHandler> handler; // through its process and a session
    template <class Archive>
    void serialize(Archive& ar, const unsigned int) {
        ar& boost::serialization::base_object<Object>(*this);
        ar& wakeup_callback;
        ar& handler;
    }
};
struct AddressArbiter final : Object {
    class Callback;
    std::vector<std::shared_ptr<Thread>> waiting_threads;
    std::shared_ptr<Callback> timeout_callback;
    int woken = 0;
    void WakeUp(ThreadWakeupReason, std::shared_ptr<Thread>, std::shared_ptr<WaitObject>) {
        ++woken;
    }
    template <class Archive>
    void serialize(Archive& ar, const unsigned int) {
        ar& boost::serialization::base_object<Object>(*this);
        ar& waiting_threads;
        ar& timeout_callback;
    }
};
#include "arbiter-callback.inc"
} // namespace Kernel
#include "arbiter-construct.inc"

namespace Service {
struct Module {
    std::vector<std::shared_ptr<Kernel::Thread>> waiting_threads; // of the module's event
    template <class Archive>
    void serialize(Archive& ar, const unsigned int) {
        ar& waiting_threads;
    }
};
class User final : public Kernel::SessionRequestHandler {
public:
    explicit User(std::shared_ptr<Module> module_) : module(std::move(module_)) {}
    std::shared_ptr<Module> module;

private:
    SERVICE_SERIALIZATION(User, module, Module)
};
} // namespace Service
BOOST_SERIALIZATION_CONSTRUCT(Service::User)

BOOST_CLASS_EXPORT_KEY(Service::User)
BOOST_CLASS_EXPORT_KEY(Kernel::Thread)
BOOST_CLASS_EXPORT_KEY(Kernel::AddressArbiter)
BOOST_CLASS_EXPORT_KEY(Kernel::AddressArbiter::Callback)
SERIALIZE_EXPORT_IMPL(Service::User)
SERIALIZE_EXPORT_IMPL(Kernel::Thread)
SERIALIZE_EXPORT_IMPL(Kernel::AddressArbiter)
SERIALIZE_EXPORT_IMPL(Kernel::AddressArbiter::Callback)

// What a process holds: kernel objects, and the services its sessions lead to. One of the four comes
// first in the state.
struct Root {
    std::vector<std::shared_ptr<Kernel::Object>> objects;
    std::shared_ptr<Kernel::WakeupCallback> callback;
    std::shared_ptr<Kernel::SessionRequestHandler> handler;
    int first = 0;
    template <class Archive>
    void serialize(Archive& ar, const unsigned int) {
        for (int i = 0; i < 3; ++i) {
            switch ((first + i) % 3) {
            case 0: ar& objects; break;
            case 1: ar& callback; break;
            case 2: ar& handler; break;
            }
        }
    }
};
static std::string Save(const Root& root) {
    std::ostringstream out;
    oarchive ar(out);
    ar << root;
    return out.str();
}

int main() {
    const auto arbiter = std::make_shared<Kernel::AddressArbiter>();
    arbiter->timeout_callback = std::make_shared<Kernel::AddressArbiter::Callback>(arbiter.get());
    const auto module = std::make_shared<Service::Module>();
    const auto user = std::make_shared<Service::User>(module);
    const auto thread = std::make_shared<Kernel::Thread>();
    thread->wakeup_callback = arbiter->timeout_callback;
    thread->handler = user;
    arbiter->waiting_threads = {thread};
    module->waiting_threads = {thread};

    for (int order = 0; order < 4; ++order) {
        Root root{{thread, arbiter}, arbiter->timeout_callback, user, order % 3};
        if (order == 3) std::swap(root.objects[0], root.objects[1]);
        const auto state = Save(root);
        Root again;
        again.first = root.first;
        {
            std::istringstream in(state);
            iarchive ar(in);
            ar >> again;
        }
        assert(Save(again) == state);
        const auto t = std::dynamic_pointer_cast<Kernel::Thread>(again.objects[order == 3]);
        const auto a = std::dynamic_pointer_cast<Kernel::AddressArbiter>(again.objects[order != 3]);
        const auto u = std::dynamic_pointer_cast<Service::User>(again.handler);
        assert(t && a && u && t->handler == u && t->wakeup_callback == again.callback);
        assert(a->timeout_callback == again.callback && a->waiting_threads.at(0) == t);
        assert(u->module->waiting_threads.at(0) == t);
        again.callback->WakeUp(Kernel::ThreadWakeupReason::Timeout, t, nullptr);
        assert(a->woken == 1);
        a->waiting_threads.clear(), u->module->waiting_threads.clear();
    }
    arbiter->waiting_threads.clear(), module->waiting_threads.clear();
    puts("PASS states whose objects lead back to each other, each of them first");
}
