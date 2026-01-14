#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma once
#ifdef  __cplusplus
extern "C" {
#endif
struct mem_Data{

    unsigned long long real_size;
    unsigned long long algin_size;
    char *pdata;
    char* data;
    volatile int complete_flag;
};


class MemQueue
{
public:
	unsigned int m_maxItemSize; //最大的元素个数
	unsigned int m_ItemSize;   //真实的元素个数
    pthread_mutex_t m_cs;

private: 
    unsigned int m_front;
    unsigned int m_rear;
    struct mem_Data ** m_data;
public:
    MemQueue(unsigned int maxItemSize)
	{
        m_maxItemSize = maxItemSize;
        m_front = 0;
        m_rear = 0;
        m_ItemSize = 0;
        m_data = new struct mem_Data *[m_maxItemSize];
        pthread_mutex_init(&m_cs, NULL);
	}

    ~MemQueue()
    {   
        pthread_mutex_destroy(&m_cs);
        delete [] m_data;
    }   

    bool isEmpty()
    {   
        return m_front == m_rear;
    }   

    bool isFull() 
    {   
        return m_front == (m_rear + 1)%m_maxItemSize;
    }   

    bool inQueue(struct mem_Data * item)
    {
        pthread_mutex_lock(&m_cs);
        if(isFull())
		{
            pthread_mutex_unlock(&m_cs);
            return false;
        }
        m_data[m_rear] = item;
        m_rear = (m_rear + 1)%m_maxItemSize;
        pthread_mutex_unlock(&m_cs);
		return true;
    }

    struct mem_Data * outQueue() //申请内存块
    {
        pthread_mutex_lock(&m_cs);
        if(isEmpty())
        {
            pthread_mutex_unlock(&m_cs);
            return NULL;
        }
        struct mem_Data  * tmp = m_data[m_front];
        m_front = (m_front + 1)%m_maxItemSize;
        pthread_mutex_unlock(&m_cs);
        return tmp;
    }

	int getLength()
    {
        return (m_rear-m_front+m_maxItemSize)%m_maxItemSize;
    }

    int SetEmpty()
    {   m_front = 0;
        m_rear = m_maxItemSize - 1;
        return 0;
    }
};

class MemPool : public MemQueue
{
private:
	unsigned int m_blockSize;
    struct mem_Data  * m_pMem;
public:
	
	MemPool(unsigned int maxItemSize,unsigned int blockSize):
	  MemQueue(maxItemSize),
      m_blockSize(blockSize),
	  m_pMem(NULL)
	{
        unsigned int i;
		for(i=0;i<m_maxItemSize;i++)
		{
            m_pMem = new struct mem_Data[1];

			if(!m_pMem) break;
            posix_memalign((void **)&(m_pMem->data), getpagesize(), blockSize);//new char[blockSize];
            if(!m_pMem->data)
                break;
            m_pMem->real_size = 0;
            m_pMem->algin_size = 0;
            m_pMem->complete_flag = 0;
			inQueue(m_pMem);
		}
		m_ItemSize = i;
		m_maxItemSize = m_ItemSize;
	}
	
	~MemPool()
	{
        for(unsigned int i=0;i<m_maxItemSize;i++)
		{
			m_pMem = outQueue();
			delete [] m_pMem;
		}
	}

	//申请内存
    struct mem_Data  * GetMem()
	{
		return outQueue();
	}

	//回收内存
    bool PutMem(struct mem_Data  * pMem)
	{
		if(!pMem) return false;
		return inQueue(pMem);
	}
	//清空数据
	void ClearData()
	{
        for(unsigned int i=0;i<m_ItemSize;i++)//只清空真实的数据
		{
			m_pMem = GetMem();
            memset(m_pMem,0,m_blockSize);
			PutMem(m_pMem);
		}
	}
};
#ifdef  __cplusplus
}
#endif  /* end of __cplusplus */
