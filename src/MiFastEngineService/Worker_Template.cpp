#include "Worker_Template.h"
#include "Log.h"
#include "Common.h"
#include <Windows.h>
#include <thread>

static HANDLE g_hExitEvent = NULL;
static std::thread work_thread;

static int thread_func()
{
    while (true)
    {
        // Wait for exit event
        if (WaitForSingleObject(g_hExitEvent, 1000) == WAIT_OBJECT_0)
            break;

    }

    return 0;
}

void Worker_Template::start()
{
    // Create a exit event
    g_hExitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    // Start a thread
    work_thread = std::thread(thread_func);
}

void Worker_Template::stop()
{
    // Set exit event to stop thread
    if (g_hExitEvent != NULL)
    {
        SetEvent(g_hExitEvent);
        CloseHandle(g_hExitEvent);
        g_hExitEvent = NULL;
    }
    // Wait for thread to exit
    if (work_thread.joinable())
        work_thread.join();
}