// PerProvider.cpp
//

#include <cstddef>
#include <cstdint>
#include <memory>

#include <iostream>

using namespace std;

class Manager;

class PerProviderDataWrapper
{
public:
    PerProviderDataWrapper() = delete;
    PerProviderDataWrapper(Manager& mgr) : m_manager(mgr) {}
    ~PerProviderDataWrapper();

    bool createDataIfNeeded();
    std::byte* getData() const
    {
        return m_data.get();
    }

private:
    Manager& m_manager;
    std::unique_ptr<std::byte[]> m_data;
};

class Provider
{
public:
    Provider() = delete;
    Provider(Manager& mgr) : m_perProviderDataWrapper(mgr) {}

    PerProviderDataWrapper& getPerProviderDataWrapper()
    {
        return m_perProviderDataWrapper;
    }

private:
    PerProviderDataWrapper m_perProviderDataWrapper;
};

template <typename T>
struct DLinkedListNode
{
    T *m_pPrev;
    T *m_pNext;
};

class MemberBase : public DLinkedListNode<MemberBase>
{
public:
    using Links = DLinkedListNode<MemberBase>;

    MemberBase() = delete;
    MemberBase(Manager& mgr, const char* name);

    std::byte* get(Provider* provider);
    std::byte* set(Provider* provider);

    virtual void construct(std::byte* memBase) = 0;
    virtual void destruct(std::byte* memBase) = 0;

    // Just for debugging
    const char* m_name;

    std::size_t m_offset = 0;

protected:
    // There two just for degubbing
    std::size_t m_size;
    std::size_t m_align;
};

template <typename T>
class Member : public MemberBase
{
public:
    Member(Manager& mgr, const char* name);

    T& get(Provider* provider);
    T& set(Provider* provider, T newval);

    virtual void construct(std::byte* memBase);
    virtual void destruct(std::byte* memBase);

private:
    std::uintptr_t alignUp(std::uintptr_t addr, std::size_t align) const
    {
        return (addr + (align - 1)) & ~(align - 1);
    }
};

class Manager
{
public:
    void addMember(MemberBase* pMember);

    std::size_t getMemorySize() const;

    void construct_all(std::byte* pMem);
    void destruct_all(std::byte* pMem);

    MemberBase::Links m_fakeHead;
    MemberBase* m_pTail = static_cast<MemberBase*>(&m_fakeHead);

    std::uintptr_t m_currentOffset = 0;
};

PerProviderDataWrapper::~PerProviderDataWrapper()
{
    m_manager.destruct_all(m_data.get());
}

bool PerProviderDataWrapper::createDataIfNeeded()
{
    if (m_data) [[likely]]
        return false;

    m_data = std::make_unique<std::byte[]>(m_manager.getMemorySize());
    m_manager.construct_all(m_data.get());

    
    return true;
}

void Manager::addMember(MemberBase* pMember)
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
    for (MemberBase *p=m_fakeHead.m_pNext; p; p = p->m_pNext)
    {
        p->construct(pMem);
    }
}

void Manager::destruct_all(std::byte* pMem)
{
    for (MemberBase *p=m_pTail; p->m_pPrev; p=p->m_pPrev)
    {
        p->destruct(pMem);
    }
}

MemberBase::MemberBase(Manager &mgr, const char* name) : m_name(name)
{
    mgr.addMember(this);
}

// NOTE: perhaps badly named!
std::byte* MemberBase::get(Provider* provider)
{
    PerProviderDataWrapper& ppd = provider->getPerProviderDataWrapper();
    ppd.createDataIfNeeded();
    return ppd.getData()+m_offset;
}

template <typename T>
Member<T>::Member(Manager& mgr, const char* name) : MemberBase(mgr, name)
{
    m_size = sizeof(T);
    m_align = alignof(T);

    mgr.m_currentOffset = alignUp(mgr.m_currentOffset, alignof(T));
    m_offset = mgr.m_currentOffset;
    mgr.m_currentOffset += sizeof(T);
}

template <typename T>
T& Member<T>::get(Provider* provider)
{
    return *(T*)MemberBase::get(provider);
}

template <typename T>
T& Member<T>::set(Provider* provider, T newval)
{
    auto& val = *(T*)MemberBase::get(provider);
    val = newval;
    return val;
}

template <typename T>
void Member<T>::construct(std::byte* memBase)
{
    // NOTE: 'memBase' is the base of the entire memory block!
    //  We add the offset to get to our location.
    new(memBase+m_offset) T();
}

template <typename T>
void Member<T>::destruct(std::byte* memBase)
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
        cout << "~" << m_name << endl;
    }

    const char* m_name = "AClass()";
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
        cout << "~" << m_name << endl;
    }

    const char* m_name = "BClass()";
};

class Test
{
public:
    Manager m_manager;
    Member<char> a{ m_manager, "a" };
    Member<int> b{ m_manager, "b" };
    Member<double> c{ m_manager, "c" };
    Member<AClass> d{ m_manager, "d" };
    Member<BClass> e{ m_manager, "e" };
};

int main()
{
    Test t;
    Provider p1(t.m_manager);
    t.b.set(&p1, 1);
    cout << t.b.get(&p1) << endl;
    Provider p2(t.m_manager);
    t.b.set(&p2, 2);
    cout << t.b.get(&p1) << endl;
    cout << t.b.get(&p2) << endl;

    cout << "sizeof(Member) = " << sizeof(Member<char>) << endl;

    return 0;
}
