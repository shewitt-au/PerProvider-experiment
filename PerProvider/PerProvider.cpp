// PerProvider.cpp
//

#include <cstddef>
#include <iostream>

using namespace std;

class Manager;
class MemberBase;

struct DLinkedListNode
{
    MemberBase *m_pPrev = nullptr;
    MemberBase *m_pNext = nullptr;
};

class MemberBase : public DLinkedListNode
{
public:
    MemberBase() = delete;
    MemberBase(Manager& mgr, const char* name);

protected:
    std::size_t m_align;

private:
    const char* m_name;
};

template <typename T>
class Member : public MemberBase
{
public:
    Member(Manager& mgr, const char* name) : MemberBase(mgr, name)
    {
        m_align = alignof(T);
        cout << "alignof(T) = " << m_align << endl;
    }
};

class Manager
{
public:
    void addMember(MemberBase* pMember);
    DLinkedListNode m_fakeHead;
    MemberBase* m_pTail = static_cast<MemberBase*>(&m_fakeHead);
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
};

int main()
{
    Test t;

    cout << "sizeof(Member) = " << sizeof(Member<char>) << endl;

    return 0;
}
