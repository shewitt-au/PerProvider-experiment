// PerProvider.cpp
//

#include <cstddef>
#include <cstdint>
#include <memory>

#include <iostream>

using namespace std;

class Manager;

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
    void construct();
    void destruct();

    MemberBase::Links m_fakeHead;
    MemberBase* m_pTail = static_cast<MemberBase*>(&m_fakeHead);

    std::uintptr_t m_currentOffset = 0;
    std::shared_ptr<char[]> m_pMemory;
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

    virtual void construct(std::uintptr_t mem)
    {
        new(reinterpret_cast<char*>(mem)) T();
    }

    virtual void destruct(std::uintptr_t mem)
    {
        reinterpret_cast<T*>(mem)->~T();
    }

    T* get()
    {
        return reinterpret_cast<T*>(m_offset);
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

void Manager::construct()
{
    m_pMemory = std::shared_ptr<char[]>(new char[m_currentOffset]);

    for (MemberBase *p=m_fakeHead.m_pNext; p; p = p->m_pNext)
    {
        p->m_offset += reinterpret_cast<std::intptr_t>(m_pMemory.get());
        p->construct(p->m_offset);
        cout << p->m_name << endl;
    }
}

void Manager::destruct()
{
    for (MemberBase *p=m_pTail; p->m_pPrev; p=p->m_pPrev)
    {
        p->destruct(reinterpret_cast<std::uintptr_t>(p));
    }
}

MemberBase::MemberBase(Manager &mgr, const char* name) : m_name(name)
{
    mgr.addMember(this);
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
    t.m_mgr.construct();
    t.m_mgr.destruct();

    cout << "sizeof(Member) = " << sizeof(Member<char>) << endl;

    return 0;
}
