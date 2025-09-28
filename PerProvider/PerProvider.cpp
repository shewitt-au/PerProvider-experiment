// PerProvider.cpp
//

#include <cstddef>
#include <cstdint>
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

protected:
    // There two just for degubbing
    std::size_t m_size = 0;
    std::size_t m_align = 0;

    std::uintptr_t m_offset = 0;

private:
    const char* m_name;
};

class Manager
{
public:
    void addMember(MemberBase* pMember);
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

private:
    std::uintptr_t alignUp(std::uintptr_t addr, std::size_t align)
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

MemberBase::MemberBase(Manager &mgr, const char* name) : m_name(name)
{
    mgr.addMember(this);
}

class Test
{
public:
    Manager m_mgr;
    Member<char> a{ m_mgr, "a" };
    Member<int> b{ m_mgr, "b" };
    Member<double> c{ m_mgr, "c" };
};

int main()
{
    Test t;

    cout << "sizeof(Member) = " << sizeof(Member<char>) << endl;

    return 0;
}
