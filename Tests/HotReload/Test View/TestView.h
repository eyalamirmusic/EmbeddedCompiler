#pragma once

#include <eacp/GPU/GPU.h>

// What the host and the plugin of ViewPluginTests.cpp both include.
struct TestView : eacp::GPU::GPUView
{
    TestView() { ++liveCount; }
    ~TestView() override { --liveCount; }

    virtual int getNumber() const = 0;
    virtual const eacp::GPU::Device* getDevice() const = 0;

    // The host and all generations have to share this one.
    static inline int liveCount = 0;
};
