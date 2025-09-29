// PerProvider.cpp
//

#include <cstddef>
#include <cstdint>
#include <memory>

#include <iostream> // For debugging
using namespace std;

class Manager;

/*
 * This class needs to embedded into every provider. It responsible for managing the memory for
 * per-provider data and contained object construction/destruction. Justification for its existence:
 * 
 * - We currently use a `std::map` in `PerProvider` to map to a provider specific-data from a
 *   provider pointer. This suggests the data should be owned by the provider, and we can then
 *   throw away the map.
 * 
 * - The `EventProviderOpened` event handler in `PerProvider` handles the creation of new provider
 *   specific data in a `PerProvider` when a new provider is opened. If the data was owned by the
 *   provider this event isn't needed. This suggests the data should be owned by the provider, and
 *   we can then throw away the event.
 * 
 * - The `EventProviderDeleted` event handler in `PerProvider` handles the deletion of provider
 *   specific data in a `PerProvider` when a provider is deleted. If the data was owned by the
 *   provider the data would be deleted with the provider and this event isn't needed. This suggests
 *   the data should be owned by the provider, and we can then throw away the event.
 * 
 * - The `EventImHexClosing` event handler in `PerProvider` handles the deletion of provider specific
 *   data in a `PerProvider` when ImHex closes. If the data was owned by the provider the data would
 *   be deleted when the `PerProvider` is destructed and this event isn't needed. This suggests the
 *   data should be owned by the provider, and we can then throw away the event. I'm not sure we need
 *   this event even in the old code however.
 * 
 * - The `MovePerProviderData` event handler in `PerProvider` handles the moving of provider specific
 *   data in a `PerProvider` to another `PerProvider`. If the data was owned by the provider the data
 *   would be moved by normal move operations and this event isn't needed. This suggests the data
 *   should be owned by the provider, and we can then throw away the event.
 * 
 * I think it looks like a good idea.
 */
class PerProviderDataWrapper
{
public:
    PerProviderDataWrapper() = default;
    ~PerProviderDataWrapper();

    void createDataIfNeeded(Manager *manager);

    void setManager(Manager *manager)
    {
        m_pManager = manager;
    }

    std::byte* getData() const
    {
        return m_data.get();
    }

private:
    Manager* m_pManager;
    std::unique_ptr<std::byte[]> m_data;
};

/*
 * A mock `Provider` class.
 */
class Provider
{
public:
    Provider() = default;

    PerProviderDataWrapper& getPerProviderDataWrapper()
    {
        return m_perProviderDataWrapper;
    }

private:
    PerProviderDataWrapper m_perProviderDataWrapper;
};

/*
 * We link all `PerProvider`’s (used in a single client) together is a doubly linked
 * list. We do this for two reasons. The first is that we allocate a single memory
 * block for all `PerProvider` contained types used in client class instance. The
 * problem is that we don’t know how much memory we need until all `PerProvider`s have
 * been constructed. When the class is constructed all the `PerProviders` are linked
 * together in a list. After construction we know much memory all the `PerProvider`s
 * need. We can then traverse this list to construct all of the `PerProvider`’s
 * contained types. The second reason is we can later traverse the list backwards to
 * destuct the objects. This gives a more deterministic construction/destruction order.
*/
template <typename T>
struct PerProviderBaseLinkNode
{
    T *m_pPrev;
    T *m_pNext;
};

/*
 * Place all the stuff that doesn't need to be templated here.
 * One reason for this factoring is that it may reduce code
 * bloat. The other is it makes it easier to make a linked list.
 * It curretly use virtual function the communicate with the
 * derived class. This overhead could possibly be removed by
 * using the curiously recurring template pattern (CRTP).
 */
class PerProviderBase : public PerProviderBaseLinkNode<PerProviderBase>
{
public:
    using Links = PerProviderBaseLinkNode<PerProviderBase>;

    PerProviderBase() = delete;
    PerProviderBase(Manager& mgr, const char* name);

    std::byte* get(Provider* provider);

    virtual void construct(std::byte* memBase) = 0;
    virtual void destruct(std::byte* memBase) = 0;

    // Just for debugging
    const char* m_name;

protected:
    Manager* m_pManager; // No choice but to store here.
    std::size_t m_offset = 0;

    // There two just for degubbing
    std::size_t m_size;
    std::size_t m_align;
};

/*
 *  I was wondering when we'd get to this.
 */
template <typename T>
class PerProvider : public PerProviderBase
{
public:
    PerProvider(Manager& mgr, const char* name);

    T& get(Provider* provider);
    T& set(Provider* provider, T newval);

    virtual void construct(std::byte* memBase);
    virtual void destruct(std::byte* memBase);

private:
    std::uintptr_t alignUp(std::uintptr_t addr, std::size_t align) const
    {
        // Make such sure each type is aligned properly.
        return (addr + (align - 1)) & ~(align - 1);
    }
};

/*
* This class allows us to traverse the linked `PerProvider` instances in a
* client both forwards and backwards.It tracks the offsets of the types in
* the unified memory block.One of these should be embedded in each client.
* Each `PerProvider` needs the be constructed with reference to it.
*/
class Manager
{
public:
    Manager() = default;

    void addMember(PerProviderBase* pMember);
    std::size_t getMemorySize() const;
    void construct_all(std::byte* pMem);
    void destruct_all(std::byte* pMem);

    PerProviderBase::Links m_fakeHead;
    PerProviderBase* m_pTail = static_cast<PerProviderBase*>(&m_fakeHead);

    std::uintptr_t m_currentOffset = 0;
};

PerProviderDataWrapper::~PerProviderDataWrapper()
{
    m_pManager->destruct_all(m_data.get());
}

void PerProviderDataWrapper::createDataIfNeeded(Manager* manager)
{
    if (m_data) [[likely]]
        return;

    m_pManager = manager;
    m_data = std::make_unique<std::byte[]>(m_pManager->getMemorySize());
    manager->construct_all(m_data.get());
}

void Manager::addMember(PerProviderBase* pMember)
{
    m_pTail->m_pNext = pMember;
    pMember->m_pPrev = m_pTail;
    m_pTail = pMember;
}

std::size_t Manager::getMemorySize() const
{
    return m_currentOffset;
}

void Manager::construct_all(std::byte* pMem)
{
    for (PerProviderBase *p=m_fakeHead.m_pNext; p; p = p->m_pNext)
    {
        p->construct(pMem);
    }
}

void Manager::destruct_all(std::byte* pMem)
{
    for (PerProviderBase *p=m_pTail; p->m_pPrev; p=p->m_pPrev)
    {
        p->destruct(pMem);
    }
}

PerProviderBase::PerProviderBase(Manager &mgr, const char* name) : m_name(name)
{
    m_pManager = &mgr;
    mgr.addMember(this);
}

// NOTE: perhaps badly named!
std::byte* PerProviderBase::get(Provider* provider)
{
    PerProviderDataWrapper& ppd = provider->getPerProviderDataWrapper();
    ppd.createDataIfNeeded(m_pManager);
    return ppd.getData()+m_offset;
}

template <typename T>
PerProvider<T>::PerProvider(Manager& mgr, const char* name) : PerProviderBase(mgr, name)
{
    // Just for debugging
    m_size = sizeof(T);
    m_align = alignof(T);

    mgr.m_currentOffset = alignUp(mgr.m_currentOffset, alignof(T));
    m_offset = mgr.m_currentOffset;
    mgr.m_currentOffset += sizeof(T);
}

template <typename T>
T& PerProvider<T>::get(Provider* provider)
{
    return *(T*)PerProviderBase::get(provider);
}

template <typename T>
T& PerProvider<T>::set(Provider* provider, T newval)
{
    auto& val = *(T*)PerProviderBase::get(provider);
    val = newval;
    return val;
}

template <typename T>
void PerProvider<T>::construct(std::byte* memBase)
{
    // NOTE: 'memBase' is the base of the entire memory block!
    //  We add the offset to get to our location.
    new(memBase+m_offset) T();
}

template <typename T>
void PerProvider<T>::destruct(std::byte* memBase)
{
    // NOTE: 'memBase' is the base of the entire memory block!
    //  We add the offset to get to our location.
    reinterpret_cast<T*>(memBase+m_offset)->~T();
}

// ------ Testing code ------ //

class AClass
{
public:
    AClass()
    {
        cout << m_name << endl;
    }

    ~AClass()
    {
        cout << "Destruct - " << m_name << endl;
    }

    const char* m_name = "AClass::AClass()";
};

class BClass
{
public:
    BClass()
    {
        cout << m_name << endl;
    }

    ~BClass()
    {
        cout << "Destruct - " << m_name << endl;
    }

    const char* m_name = "BClass::BClass()";
};

class Test
{
public:
    void print(Provider *provider)
    {
        cout << "a = " << a.get(provider) << endl;
        cout << "b = " << b.get(provider) << endl;
        cout << "c = " << c.get(provider) << endl;
        cout << "d = " << d.get(provider).m_name << endl;
        cout << "e = " << e.get(provider).m_name << endl;
    }

    // We need one of these
    Manager m_manager;

    // These need to reference it
    PerProvider<char> a{ m_manager, "a" };
    PerProvider<int> b{ m_manager, "b" };
    PerProvider<double> c{ m_manager, "c" };
    PerProvider<AClass> d{ m_manager, "d" };
    PerProvider<BClass> e{ m_manager, "e" };
};

int main()
{
    Provider p1;
    Provider p2;
    Test t;
    t.print(&p1);
    t.print(&p2);

    return 0;
}
