#pragma once

#include "kisCore.h"
#include "kisMem.h"

#include <new>
#include <string.h>

#if defined(DEBUG)
#include "kisStringANSIStatic.h"
#endif

template<typename T>
class kisArray
{
public:
    //--------------------------------------------------------------------------
    //--------------------------------------------------------------------------
    class Iterator
    {
        friend class kisArray<T>;

    public:
        Iterator(kisArray<T>& array) :
            m_array(array)
        {
        }

        bool operator!=(const Iterator& other)
        {
            return &m_array != &other.m_array || m_pos != other.m_pos;
        }

        T& operator*()
        {
            return m_array[m_pos];
        }

        const Iterator& operator++()
        {
            m_pos++;
            return *this;
        }

    private:
        kisArray<T>& m_array;
        uint32_t m_pos = 0;
    };

    //--------------------------------------------------------------------------
    //--------------------------------------------------------------------------
    class ConstIterator
    {
        friend class kisArray<T>;

    public:
        ConstIterator(const kisArray<T>& array) :
            m_array(array)
        {
        }

        bool operator!=(const ConstIterator& other)
        {
            return &m_array != &other.m_array || m_pos != other.m_pos;
        }

        const T& operator*() const
        {
            return m_array[m_pos];
        }

        const ConstIterator& operator++()
        {
            m_pos++;
            return *this;
        }

    private:
        const kisArray<T>& m_array;
        uint32_t m_pos = 0;
    };

    //--------------------------------------------------------------------------
    //--------------------------------------------------------------------------
    kisArray(uint32_t reserve = 0)
    {
        if(reserve > 0)
        {
            m_elements = (T*)KIS_ALLOC(sizeof(T) * reserve, kisMemTag::Core, "kisArray.elements");
        }
        else
        {
            m_elements = nullptr;
        }

        m_capacity = reserve;
        m_nElements = 0;
    }

    ~kisArray()
    {
        deallocate();
    }

    // The elements are owned: copying would free them twice.
    kisArray(const kisArray&) = delete;
    kisArray& operator=(const kisArray&) = delete;

    void add(const T& elem)
    {
        fit(m_nElements + 1);
        m_elements[m_nElements] = elem;
        m_nElements++;
    }

    T& add()
    {
        fit(m_nElements + 1);
        new(m_elements + m_nElements) T();
        m_nElements++;
        return m_elements[m_nElements - 1];
    }

    //--------------------------------------------------------------------------
    // Appends count elements copied from elems. T must be trivially copyable.
    //--------------------------------------------------------------------------
    void add(const T* elems, uint32_t count)
    {
        fit(m_nElements + count);
        if(count > 0)
        {
            memcpy(m_elements + m_nElements, elems, count * sizeof(T));
        }
        m_nElements += count;
    }

    //--------------------------------------------------------------------------
    // Grows or shrinks to num elements. New elements are value-initialized (zero for plain data).
    //--------------------------------------------------------------------------
    void resize(uint32_t num)
    {
        fit(num);
        for(uint32_t i = m_nElements; i < num; i++)
        {
            new(m_elements + i) T();
        }
        for(uint32_t i = num; i < m_nElements; i++)
        {
            m_elements[i].~T();
        }
        m_nElements = num;
    }

    //--------------------------------------------------------------------------
    // Allocates room for at least num elements without adding any.
    //--------------------------------------------------------------------------
    void reserve(uint32_t num)
    {
        fit(num);
    }

    void empty()
    {
        for(uint32_t i = 0; i < m_nElements; i++)
        {
            m_elements[i].~T();
        }

        m_nElements = 0;
    }

    void deallocate()
    {
        empty();

        KIS_FREE(m_elements);
        m_elements = nullptr;
        m_capacity = 0;
    }

    void removeUnordered(uint32_t index)
    {
        KIS_ASSERT(index < m_nElements);
        (m_elements + index)->~T();
        if(index < m_nElements - 1)
        {
            m_elements[index] = m_elements[m_nElements - 1];
        }
        m_nElements--;
    }

    T* dataPointer()
    {
        return m_elements;
    }

    const T* dataPointer() const
    {
        return m_elements;
    }

    uint32_t num() const
    {
        return m_nElements;
    }

    uint32_t capacity() const
    {
        return m_capacity;
    }

    T& operator[](uint32_t index)
    {
        return m_elements[index];
    }

    const T& operator[](uint32_t index) const
    {
        return m_elements[index];
    }

    Iterator begin()
    {
        Iterator beginItr(*this);
        beginItr.m_pos = 0;
        return beginItr;
    }

    Iterator end()
    {
        Iterator endItr(*this);
        endItr.m_pos = num();
        return endItr;
    }

    ConstIterator begin() const
    {
        ConstIterator beginItr(*this);
        beginItr.m_pos = 0;
        return beginItr;
    }

    ConstIterator end() const
    {
        ConstIterator endItr(*this);
        endItr.m_pos = num();
        return endItr;
    }

private:

    void fit(uint32_t num)
    {
        if(num <= m_capacity)
        {
            return;
        }

        uint32_t newCapacity = kisMax((uint32_t)1, m_capacity);
        while(num > newCapacity)
        {
            newCapacity *= 2;
        }

        if(newCapacity > m_capacity)
        {
            T* newElements = (T*)KIS_ALLOC(newCapacity * sizeof(T), kisMemTag::Core, "kisArray.elements");
            for(uint32_t i = 0; i < m_nElements; i++)
            {
                newElements[i] = m_elements[i];
            }

            if(m_elements != nullptr)
            {
                KIS_FREE(m_elements);
            }

            m_elements = newElements;
            m_capacity = newCapacity;
        }
    }

    T* m_elements;
    uint32_t m_nElements;
    uint32_t m_capacity;
};
