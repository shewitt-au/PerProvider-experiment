// PerProvider.cpp
//

#include <cstddef>
#include <cstdint>

#include <iostream>

using namespace std;

class Manager;

class PerProviderData
{
public:
    PerProviderData() = delete;
  
    PerProviderData(Manager& mgr) : m_mgr(mgr)
    {
    }

    Manager& m_mgr;
    void* m_data = nullptr;
};

class Provider
{
public:
    Provider() = delete;
    Provider(Manager& mgr) : m_perProviderData(mgr) {}

    PerProviderData m_perProviderData;
};

template <typename T>
struct DLinkedListNode
{
    T *m_pPrev = nullptr;
    T *m_pNext = nullptr;
};

class MemberBase : public DLinkedListNode<MemberBase>
{
public:
    using Links = DLinkedListNode<MemberBase>;

    MemberBase() = delete;
    MemberBase(Manager& mgr, const char* name);

    void* get(Provider* provider);
    void* set(Provider* provider);

    virtual void construct(std::uintptr_t mem) = 0;
    virtual void destruct(std::uintptr_t mem) = 0;

    // Just for debugging
    const char* m_name;

    std::uintptr_t m_offset = 0;

protected:
    // There two just for degubbing
    std::size_t m_size = 0;
    std::size_t m_align = 0;
};

class Manager
{
public:
    void addMember(MemberBase* pMember);

    void* allocate()
    {
        return new char[m_currentOffset];
    }

    void construct(void *pMem);
    void destruct(void* pMem);

    MemberBase::Links m_fakeHead;
    MemberBase* m_pTail = static_cast<MemberBase*>(&m_fakeHead);

    std::uintptr_t m_currentOffset = 0;
};

template <typename T>
class Member : public MemberBase
{
public:
    Member(Manager& mgr, const char* name) : MemberBase(mgr, name)
    {
        m_size = sizeof(T);
        m_align = alignof(T);

        mgr.m_currentOffset = alignUp(mgr.m_currentOffset, alignof(T));
        m_offset = mgr.m_currentOffset;
        mgr.m_currentOffset += sizeof(T);
    }

    T& get(Provider* provider)
    {
        return *(T*)MemberBase::get(provider);
    }

    T& set(Provider* provider, T newval)
    {
        auto &val = *(T*)MemberBase::get(provider);
        val = newval;
        return val;
    }

    virtual void construct(std::uintptr_t mem)
    {
        new(reinterpret_cast<char*>(mem)) T();
    }

    virtual void destruct(std::uintptr_t mem)
    {
        reinterpret_cast<T*>(mem)->~T();
    }

private:
    std::uintptr_t alignUp(std::uintptr_t addr, std::size_t align) const
    {
        return (addr+(align-1)) & ~(align-1);
    }
};

void Manager::addMember(MemberBase* pMember)
{
    m_pTail->m_pNext = pMember;
    pMember->m_pPrev = m_pTail;
    m_pTail = pMember;
}

void Manager::construct(void* pMem)
{
    for (MemberBase *p=m_fakeHead.m_pNext; p; p = p->m_pNext)
    {
        auto mem = reinterpret_cast<std::uintptr_t>(pMem);
        p->construct(mem);
    }
}

void Manager::destruct(void* pMem)
{
    for (MemberBase *p=m_pTail; p->m_pPrev; p=p->m_pPrev)
    {
        auto mem = reinterpret_cast<std::uintptr_t>(pMem);
        p->destruct(mem);
    }
}

MemberBase::MemberBase(Manager &mgr, const char* name) : m_name(name)
{
    mgr.addMember(this);
}

// NOTE: perhaps badly named!
void* MemberBase::get(Provider* provider)
{
    PerProviderData& ppd = provider->m_perProviderData;
    if (!ppd.m_data) [[unlikely]]
    {
        ppd.m_data = ppd.m_mgr.allocate();
        ppd.m_mgr.construct(ppd.m_data);
    }

    return (char*)ppd.m_data + m_offset;
}

class AClass
{
public:
    AClass()
    {
        cout << "AClass()\n";
    }

    ~AClass()
    {
        cout << "~AClass()\n";
    }
};

class BClass
{
public:
    BClass()
    {
        cout << "BClass()\n";
    }

    ~BClass()
    {
        cout << "~BClass()\n";
    }
};

class Test
{
public:
    Manager m_mgr;
    Member<char> a{ m_mgr, "a" };
    Member<int> b{ m_mgr, "b" };
    Member<double> c{ m_mgr, "c" };
    Member<AClass> d{ m_mgr, "d" };
    Member<BClass> e{ m_mgr, "e" };
};

int main()
{
    Test t;
    Provider p1(t.m_mgr);
    t.b.set(&p1, 1);
    cout << t.b.get(&p1) << endl;
    Provider p2(t.m_mgr);
    t.b.set(&p2, 2);
    cout << t.b.get(&p1) << endl;
    cout << t.b.get(&p2) << endl;

    //t.m_mgr.construct();
    //t.m_mgr.destruct();

    cout << "sizeof(Member) = " << sizeof(Member<char>) << endl;

    return 0;
}
