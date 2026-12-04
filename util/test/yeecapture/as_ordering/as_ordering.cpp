#include <d3d12.h>
#include <dxgi1_4.h>
#include <windows.h>
#include <wrl/client.h>
#include <cstdio>
#include <string>
#include <vector>
#include "renderdoc_app.h"

using Microsoft::WRL::ComPtr;
static void check(HRESULT hr)
{
  if(FAILED(hr))
  {
    printf("HRESULT %08x\n", (unsigned)hr);
    ExitProcess(2);
  }
}

int main(int argc, char **argv)
{
  if(argc != 4)
    return 2;
  const bool chain = argc > 2 && strcmp(argv[2], "chain") == 0;
  const bool fresh = argc > 2 && strcmp(argv[2], "fresh") == 0;
  const bool endFrame = strcmp(argv[2], "end-frame") == 0;
  const bool active = strcmp(argv[2], "active") == 0 || endFrame;
  const bool release = strcmp(argv[2], "release") == 0;
  const bool reset = strcmp(argv[2], "reset") == 0;
  const bool forward = strcmp(argv[2], "forward") == 0;
  const bool rewind = strcmp(argv[2], "rewind") == 0;
  const bool transitive = strcmp(argv[2], "transitive") == 0;
  const bool reverse =
      strcmp(argv[2], "reverse") == 0 || release || reset || forward || rewind || transitive;
  const bool abandon = strcmp(argv[2], "abandon") == 0;
  if(!chain && !fresh && !active && !reverse && !abandon && strcmp(argv[2], "reuse") != 0)
    return 2;
  RENDERDOC_API_1_6_0 *api = nullptr;
  HMODULE capture = GetModuleHandleA("yeecapture.dll");
  if(!capture)
    return 3;
  auto getApi = (pRENDERDOC_GetAPI)GetProcAddress(capture, "RENDERDOC_GetAPI");
  if(!getApi || !getApi(eRENDERDOC_API_Version_1_6_0, (void **)&api))
    return 4;
  api->SetCaptureFilePathTemplate(argv[1]);
  api->SetCaptureOptionU32(eRENDERDOC_Option_DebugOutputMute, 0);
  ComPtr<ID3D12Device5> dev;
  check(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&dev)));
  ComPtr<ID3D12CommandQueue> queue;
  ComPtr<ID3D12CommandQueue> consumer;
  ComPtr<ID3D12CommandAllocator> consumerAlloc;
  ComPtr<ID3D12GraphicsCommandList4> consumerList;
  ComPtr<ID3D12Fence> dependency, done;
  D3D12_COMMAND_QUEUE_DESC q = {};
  check(dev->CreateCommandQueue(&q, IID_PPV_ARGS(&queue)));
  ComPtr<ID3D12CommandAllocator> alloc;
  check(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc)));
  ComPtr<ID3D12GraphicsCommandList4> list;
  check(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr,
                               IID_PPV_ARGS(&list)));
  ComPtr<ID3D12Fence> fence;
  check(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
  HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  UINT64 serial = 0;
  auto submit = [&]() {
    check(list->Close());
    ID3D12CommandList *lists[] = {list.Get()};
    queue->ExecuteCommandLists(1, lists);
    check(queue->Signal(fence.Get(), ++serial));
    check(fence->SetEventOnCompletion(serial, event));
    if(WaitForSingleObject(event, 10000) != WAIT_OBJECT_0)
      ExitProcess(5);
    check(dev->GetDeviceRemovedReason());
    check(alloc->Reset());
    check(list->Reset(alloc.Get(), nullptr));
  };
  auto buffer = [&](UINT64 size, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES state,
                    D3D12_RESOURCE_FLAGS flags, const wchar_t *name) {
    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = heapType;
    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = desc.DepthOrArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    desc.Flags = flags;
    ComPtr<ID3D12Resource> ret;
    check(dev->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr,
                                       IID_PPV_ARGS(&ret)));
    ret->SetName(name);
    return ret;
  };
  const UINT triangles = 1024;
  auto vertices = buffer(triangles * 9 * sizeof(float), D3D12_HEAP_TYPE_UPLOAD,
                         D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_FLAG_NONE, L"Vertices");
  float *v = nullptr;
  check(vertices->Map(0, nullptr, (void **)&v));
  for(UINT i = 0; i < triangles; i++)
  {
    float x = float(i % 32), y = float(i / 32);
    float tri[] = {x, y, 0, x + 0.9f, y, 0, x, y + 0.9f, 0};
    memcpy(v + i * 9, tri, sizeof(tri));
  }
  vertices->Unmap(0, nullptr);
  const UINT64 capacity = 8 * 1024 * 1024;
  auto source = buffer(capacity, D3D12_HEAP_TYPE_DEFAULT,
                       D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,
                       D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, L"Reused build source");
  auto dest = buffer(capacity, D3D12_HEAP_TYPE_DEFAULT,
                     D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,
                     D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, L"Copied BLAS");
  auto chained = buffer(capacity, D3D12_HEAP_TYPE_DEFAULT,
                        D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,
                        D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, L"Chained BLAS");
  auto scratch = buffer(capacity, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                        D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, L"Scratch");
  auto query = buffer(256, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                      D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, L"Postbuild result");
  auto readback = buffer(256, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST,
                         D3D12_RESOURCE_FLAG_NONE, L"Postbuild readback");
  D3D12_RESOURCE_BARRIER uav = {};
  uav.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
  D3D12_RAYTRACING_GEOMETRY_DESC geom = {};
  geom.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
  geom.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
  geom.Triangles.VertexBuffer.StartAddress = vertices->GetGPUVirtualAddress();
  geom.Triangles.VertexBuffer.StrideInBytes = 12;
  geom.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
  geom.Triangles.VertexCount = triangles * 3;
  D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC build = {};
  build.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
  build.Inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_COMPACTION;
  build.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
  build.Inputs.NumDescs = 1;
  build.Inputs.pGeometryDescs = &geom;
  build.DestAccelerationStructureData = source->GetGPUVirtualAddress();
  build.ScratchAccelerationStructureData = scratch->GetGPUVirtualAddress();
  if(!fresh)
  {
    list->BuildRaytracingAccelerationStructure(&build, 0, nullptr);
    list->ResourceBarrier(1, &uav);
    submit();
  }
  if(abandon)
  {
    // Record a different source version, then discard it without execution.
    geom.Triangles.VertexCount = 17 * 3;
    list->BuildRaytracingAccelerationStructure(&build, 0, nullptr);
    check(list->Close());
    check(alloc->Reset());
    check(list->Reset(alloc.Get(), nullptr));
  }
  // Reuse a tracked source address, then copy the new build before this list is submitted.
  if(active)
    api->StartFrameCapture(dev.Get(), nullptr);
  geom.Triangles.VertexCount = 3;
  list->BuildRaytracingAccelerationStructure(&build, 0, nullptr);
  list->ResourceBarrier(1, &uav);
  if(!active && !reverse)
    list->CopyRaytracingAccelerationStructure(
        dest->GetGPUVirtualAddress(), source->GetGPUVirtualAddress(),
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT);
  list->ResourceBarrier(1, &uav);
  if(chain)
  {
    list->CopyRaytracingAccelerationStructure(
        chained->GetGPUVirtualAddress(), dest->GetGPUVirtualAddress(),
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_CLONE);
    list->ResourceBarrier(1, &uav);
    geom.Triangles.VertexCount = 17 * 3;
    list->BuildRaytracingAccelerationStructure(&build, 0, nullptr);
    list->ResourceBarrier(1, &uav);
  }
  if(!active)
  {
    if(reverse)
    {
      check(dev->CreateCommandQueue(&q, IID_PPV_ARGS(&consumer)));
      check(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&consumerAlloc)));
      check(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, consumerAlloc.Get(), nullptr,
                                   IID_PPV_ARGS(&consumerList)));
      check(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&dependency)));
      check(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&done)));
      ComPtr<ID3D12Fence> cpuGate;
      check(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&cpuGate)));
      if(rewind)
      {
        check(cpuGate->Signal(100));
        check(cpuGate->Signal(0));
        check(queue->Signal(dependency.Get(), 100));
        check(queue->Signal(dependency.Get(), 0));
        check(queue->Signal(done.Get(), 1));
        check(done->SetEventOnCompletion(1, event));
        if(WaitForSingleObject(event, 10000) != WAIT_OBJECT_0)
          return 5;
      }
      ComPtr<ID3D12CommandQueue> relay;
      ComPtr<ID3D12Fence> relayFence;
      if(transitive)
      {
        check(dev->CreateCommandQueue(&q, IID_PPV_ARGS(&relay)));
        check(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&relayFence)));
      }
      consumerList->CopyRaytracingAccelerationStructure(
          dest->GetGPUVirtualAddress(), source->GetGPUVirtualAddress(),
          D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT);
      consumerList->ResourceBarrier(1, &uav);
      check(consumerList->Close());
      // Enqueue the dependent copy BEFORE its producer. No CPU wait can make this registration
      // order stand in for the GPU's build -> signal -> wait -> copy dependency.
      check(queue->Wait(cpuGate.Get(), 1));
      ID3D12CommandList *copyLists[] = {consumerList.Get()};
      if(!forward)
      {
        check(consumer->Wait(transitive ? relayFence.Get() : dependency.Get(), 1));
        consumer->ExecuteCommandLists(1, copyLists);
      }
      if(transitive)
      {
        check(relay->Wait(dependency.Get(), 1));
        check(relay->Signal(relayFence.Get(), 1));
      }
      check(list->Close());
      ID3D12CommandList *buildLists[] = {list.Get()};
      queue->ExecuteCommandLists(1, buildLists);
      check(queue->Signal(dependency.Get(), 1));
      if(forward)
      {
        check(consumer->Wait(dependency.Get(), 1));
        consumer->ExecuteCommandLists(1, copyLists);
      }
      const UINT64 doneValue = rewind ? 2 : 1;
      check(consumer->Signal(done.Get(), doneValue));
      ComPtr<ID3D12CommandAllocator> replacementAllocator;
      if(reset)
      {
        check(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                          IID_PPV_ARGS(&replacementAllocator)));
        check(consumerList->Reset(replacementAllocator.Get(), nullptr));
        check(consumerList->Close());
      }
      check(cpuGate->Signal(1));
      check(done->SetEventOnCompletion(doneValue, event));
      if(WaitForSingleObject(event, 10000) != WAIT_OBJECT_0)
        return 5;
      check(dev->GetDeviceRemovedReason());
      if(release)
      {
        // Native work is finished, but deferred CPU bookkeeping may still be outstanding.
        consumerList.Reset();
        source.Reset();
        list.Reset();
        check(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr,
                                     IID_PPV_ARGS(&list)));
      }
      else
      {
        check(alloc->Reset());
        check(list->Reset(alloc.Get(), nullptr));
      }
    }
    else
    {
      submit();
    }
    api->StartFrameCapture(dev.Get(), nullptr);
  }
  D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC post = {};
  post.DestBuffer = query->GetGPUVirtualAddress();
  post.InfoType = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_CURRENT_SIZE;
  UINT64 address = (active ? source : (chain ? chained : dest))->GetGPUVirtualAddress();
  list->EmitRaytracingAccelerationStructurePostbuildInfo(&post, 1, &address);
  list->ResourceBarrier(1, &uav);
  D3D12_RESOURCE_BARRIER transition = {};
  transition.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  transition.Transition.pResource = query.Get();
  transition.Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
  transition.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
  transition.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
  list->ResourceBarrier(1, &transition);
  list->CopyBufferRegion(readback.Get(), 0, query.Get(), 0, 8);
  if(endFrame)
  {
    check(list->Close());
    ID3D12CommandList *lists[] = {list.Get()};
    queue->ExecuteCommandLists(1, lists);
  }
  else
  {
    submit();
  }
  bool saved = api->EndFrameCapture(dev.Get(), nullptr) != 0;
  UINT64 *size = nullptr;
  check(readback->Map(0, nullptr, (void **)&size));
  printf("{\"captured\":%s,\"nativeSize\":%llu}\n", saved ? "true" : "false", *size);
  FILE *result = fopen(argv[3], "w");
  if(!result)
    return 7;
  fprintf(result, "{\"captured\":%s,\"nativeSize\":%llu}\n", saved ? "true" : "false", *size);
  fclose(result);
  auto getLog = (const char *(__cdecl *)())GetProcAddress(capture, "RENDERDOC_GetLogFile");
  std::string logCopy = std::string(argv[3]) + ".log";
  if(!getLog || !CopyFileA(getLog(), logCopy.c_str(), FALSE))
    return 8;
  readback->Unmap(0, nullptr);
  CloseHandle(event);
  return saved ? 0 : 6;
}
