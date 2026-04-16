#include "DXCommon.h"
#include "Logger.h"
#include "StringUtility.h"
#include <d3d12.h>
#include <thread>
#include <cassert>
#include "externals/DirectXTex/DirectXTex.h"
#include "externals/DirectXTex/d3dx12.h"

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")

using namespace Microsoft::WRL;
using namespace StringUtility;

// --- 初期化 ---

void DXCommon::Initialize(WinAPI* winApi){
	InitializeFixFPS();
	assert(winApi);
	winApi_ = winApi;

	InitDevice();
	InitCommand();
	CreateSwapChain();
	CreateDepthBuffer();
	CreateDescriptorHeaps();
	InitRenderTargetView();
	InitDepthStancilView();
	InitFence();
	InitViewportRect();
	InitScissorRect();
	CreateDXCCompiler();
}

void DXCommon::InitDevice(){
	HRESULT hr;
#ifdef _DEBUG
	ComPtr<ID3D12Debug1> debugController = nullptr;
	if(SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))){
		debugController->EnableDebugLayer();
		debugController->SetEnableGPUBasedValidation(TRUE);
	}
#endif

	hr = CreateDXGIFactory(IID_PPV_ARGS(&dxgiFactory));
	assert(SUCCEEDED(hr));

	ComPtr<IDXGIAdapter4> useAdapter = nullptr;
	for(UINT i = 0; dxgiFactory->EnumAdapterByGpuPreference(i,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&useAdapter)) != DXGI_ERROR_NOT_FOUND; i++){
		DXGI_ADAPTER_DESC3 adapterDesc{};
		hr = useAdapter->GetDesc3(&adapterDesc);
		assert(SUCCEEDED(hr));

		if(!(adapterDesc.Flags & DXGI_ADAPTER_FLAG3_SOFTWARE)){
			Logger::Log(std::format("Use Adapter : {}\n",ConvertString(adapterDesc.Description)));
			break;
		}
		useAdapter = nullptr;
	}
	assert(useAdapter != nullptr);

	D3D_FEATURE_LEVEL featureLevels[] = {D3D_FEATURE_LEVEL_12_2, D3D_FEATURE_LEVEL_12_1, D3D_FEATURE_LEVEL_12_0};
	const char* featureLevelStrings[] = {"12.2", "12.1", "12.0"};

	for(size_t i = 0; i < _countof(featureLevels); i++){
		hr = D3D12CreateDevice(useAdapter.Get(),featureLevels[i],IID_PPV_ARGS(&device));
		if(SUCCEEDED(hr)){
			Logger::Log(std::format("FeatureLevels : {}\n",featureLevelStrings[i]));
			break;
		}
	}
	assert(SUCCEEDED(hr));
	Logger::Log("Complete create D3D12Device!!\n");

#ifdef _DEBUG
	ComPtr<ID3D12InfoQueue> infoQueue = nullptr;
	if(SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&infoQueue)))){
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION,true);
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING,true);
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR,true);

		D3D12_MESSAGE_ID denyIds[] = {D3D12_MESSAGE_ID_RESOURCE_BARRIER_MISMATCHING_COMMAND_LIST_TYPE};
		D3D12_MESSAGE_SEVERITY severrities[] = {D3D12_MESSAGE_SEVERITY_INFO};
		D3D12_INFO_QUEUE_FILTER filter{};
		filter.DenyList.NumIDs = _countof(denyIds);
		filter.DenyList.pIDList = denyIds;
		filter.DenyList.NumSeverities = _countof(severrities);
		filter.DenyList.pSeverityList = severrities;
		infoQueue->PushStorageFilter(&filter);
	}
#endif
}

void DXCommon::InitCommand(){
	HRESULT hr;
	D3D12_COMMAND_QUEUE_DESC commandQueueDesc{};
	hr = device->CreateCommandQueue(&commandQueueDesc,IID_PPV_ARGS(&commandQueue));
	assert(SUCCEEDED(hr));

	hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&commandAllocator));
	assert(SUCCEEDED(hr));

	hr = device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,commandAllocator.Get(),nullptr,IID_PPV_ARGS(&commandList));
	assert(SUCCEEDED(hr));
}

void DXCommon::CreateSwapChain(){
	swapChainDesc.Width = winApi_->kClientWidth;
	swapChainDesc.Height = winApi_->kCliantHeight;
	swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.BufferCount = 2;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

	HRESULT hr = dxgiFactory->CreateSwapChainForHwnd(commandQueue.Get(),winApi_->GetHwnd(),&swapChainDesc,nullptr,nullptr,reinterpret_cast<IDXGISwapChain1**>(swapChain.GetAddressOf()));
	assert(SUCCEEDED(hr));
}

void DXCommon::CreateDepthBuffer(){
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = winApi_->kClientWidth;
	resourceDesc.Height = winApi_->kCliantHeight;
	resourceDesc.MipLevels = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

	D3D12_HEAP_PROPERTIES heapProperties{D3D12_HEAP_TYPE_DEFAULT};
	D3D12_CLEAR_VALUE depthClearValue{DXGI_FORMAT_D24_UNORM_S8_UINT, {1.0f, 0}};

	HRESULT hr = device->CreateCommittedResource(&heapProperties,D3D12_HEAP_FLAG_NONE,&resourceDesc,D3D12_RESOURCE_STATE_DEPTH_WRITE,&depthClearValue,IID_PPV_ARGS(&depthStencilResource));
	assert(SUCCEEDED(hr));
}

void DXCommon::CreateDescriptorHeaps(){
	descriptorSizeRTV = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	descriptorSizeDSV = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
	rtvDescriptorHeap = CreateDiscriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV,2,false);
	dsvDescriptorHeap = CreateDiscriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV,1,false);
}

void DXCommon::InitRenderTargetView(){
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
	rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;

	for(uint32_t i = 0; i < 2; ++i){
		HRESULT hr = swapChain->GetBuffer(i,IID_PPV_ARGS(&swapChainResources[i]));
		assert(SUCCEEDED(hr));
		rtvHandles[i] = rtvHandle;
		device->CreateRenderTargetView(swapChainResources[i].Get(),&rtvDesc,rtvHandle);
		rtvHandle.ptr += descriptorSizeRTV;
	}
}

void DXCommon::InitDepthStancilView(){
	dsvHandle = dsvDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
	D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{DXGI_FORMAT_D24_UNORM_S8_UINT, D3D12_DSV_DIMENSION_TEXTURE2D, D3D12_DSV_FLAG_NONE};
	device->CreateDepthStencilView(depthStencilResource.Get(),&dsvDesc,dsvHandle);
}

void DXCommon::InitFence(){
	HRESULT hr = device->CreateFence(fenceValue,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence));
	assert(SUCCEEDED(hr));
	fenceEvent = CreateEvent(NULL,FALSE,FALSE,NULL);
	assert(fenceEvent != nullptr);
}

void DXCommon::InitViewportRect(){
	viewport = {0.0f, 0.0f, (float)WinAPI::kClientWidth, (float)WinAPI::kCliantHeight, 0.0f, 1.0f};
}

void DXCommon::InitScissorRect(){
	scissorRect = {0, 0, (LONG)WinAPI::kClientWidth, (LONG)WinAPI::kCliantHeight};
}

void DXCommon::CreateDXCCompiler(){
	HRESULT hr = DxcCreateInstance(CLSID_DxcUtils,IID_PPV_ARGS(&dxcUtils));
	assert(SUCCEEDED(hr));
	hr = DxcCreateInstance(CLSID_DxcCompiler,IID_PPV_ARGS(&dxcCompiler));
	assert(SUCCEEDED(hr));
	hr = dxcUtils->CreateDefaultIncludeHandler(&includeHandler);
	assert(SUCCEEDED(hr));
}

// --- 描画フロー ---

void DXCommon::PreDraw(){
	UINT bbIndex = swapChain->GetCurrentBackBufferIndex();
	barrier = CD3DX12_RESOURCE_BARRIER::Transition(swapChainResources[bbIndex].Get(),D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);
	commandList->ResourceBarrier(1,&barrier);

	commandList->OMSetRenderTargets(1,&rtvHandles[bbIndex],false,&dsvHandle);
	float clearColor[] = {0.1f, 0.25f, 0.5f, 1.0f};
	commandList->ClearRenderTargetView(rtvHandles[bbIndex],clearColor,0,nullptr);
	commandList->ClearDepthStencilView(dsvHandle,D3D12_CLEAR_FLAG_DEPTH,1.0f,0,0,nullptr);

	commandList->RSSetViewports(1,&viewport);
	commandList->RSSetScissorRects(1,&scissorRect);
}

void DXCommon::PostDraw(){
	UINT bbIndex = swapChain->GetCurrentBackBufferIndex();
	barrier = CD3DX12_RESOURCE_BARRIER::Transition(swapChainResources[bbIndex].Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);
	commandList->ResourceBarrier(1,&barrier);

	HRESULT hr = commandList->Close();
	assert(SUCCEEDED(hr));

	ID3D12CommandList* commandLists[] = {commandList.Get()};
	commandQueue->ExecuteCommandLists(1,commandLists);

	UpdateFixFPS();
	swapChain->Present(1,0);

	fenceValue++;
	commandQueue->Signal(fence.Get(),fenceValue);
	if(fence->GetCompletedValue() < fenceValue){
		fence->SetEventOnCompletion(fenceValue,fenceEvent);
		WaitForSingleObject(fenceEvent,INFINITE);
	}

	hr = commandAllocator->Reset();
	assert(SUCCEEDED(hr));
	hr = commandList->Reset(commandAllocator.Get(),nullptr);
	assert(SUCCEEDED(hr));
}

// --- リソース生成ユーティリティ ---

ComPtr<ID3D12DescriptorHeap> DXCommon::CreateDiscriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE heapType,UINT numDescriptors,bool shaderVisible){
	ComPtr<ID3D12DescriptorHeap> descriptorHeap = nullptr;
	D3D12_DESCRIPTOR_HEAP_DESC desc{heapType, numDescriptors, shaderVisible?D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE:D3D12_DESCRIPTOR_HEAP_FLAG_NONE};
	HRESULT hr = device->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&descriptorHeap));
	assert(SUCCEEDED(hr));
	return descriptorHeap;
}

ComPtr<IDxcBlob> DXCommon::CompileShader(const std::wstring& filePath,const wchar_t* profile){
	Logger::Log(ConvertString(std::format(L"Begin CompileShader, path:{}, profile:{}\n",filePath,profile)));

	ComPtr<IDxcBlobEncoding> shaderSource = nullptr;
	HRESULT hr = dxcUtils->LoadFile(filePath.c_str(),nullptr,shaderSource.GetAddressOf());
	assert(SUCCEEDED(hr));

	DxcBuffer sourceBuffer{shaderSource->GetBufferPointer(), shaderSource->GetBufferSize(), DXC_CP_UTF8};
	LPCWSTR args[] = {filePath.c_str(), L"-E", L"main", L"-T", profile, L"-Zi", L"-Qembed_debug", L"-Od", L"-Zpr"};

	ComPtr<IDxcResult> shaderResult = nullptr;
	hr = dxcCompiler->Compile(
		&sourceBuffer,
		args,
		_countof(args),
		includeHandler.Get(),
		IID_PPV_ARGS(&shaderResult)
	);
	assert(SUCCEEDED(hr));

	ComPtr<IDxcBlobUtf8> shaderError = nullptr;
	shaderResult->GetOutput(DXC_OUT_ERRORS,IID_PPV_ARGS(&shaderError),nullptr);
	if(shaderError != nullptr && shaderError->GetStringLength() != 0){
		Logger::Log(shaderError->GetStringPointer());
		assert(false);
	}

	IDxcBlob* shaderBlob = nullptr;
	hr = shaderResult->GetOutput(DXC_OUT_OBJECT,IID_PPV_ARGS(&shaderBlob),nullptr);
	assert(SUCCEEDED(hr));

	Logger::Log(ConvertString(std::format(L"Compile Succeeded, path:{}, profile:{}\n",filePath,profile)));
	return shaderBlob;
}

ComPtr<ID3D12Resource> DXCommon::CreateBufferResource(size_t sizeInBytes){
	assert(device != nullptr && "Device is null in CreateBufferResource!");
	D3D12_HEAP_PROPERTIES prop{D3D12_HEAP_TYPE_UPLOAD};
	D3D12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(sizeInBytes);
	ComPtr<ID3D12Resource> buffer;
	HRESULT hr = device->CreateCommittedResource(&prop,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&buffer));
	assert(SUCCEEDED(hr));
	return buffer;
}

ComPtr<ID3D12Resource> DXCommon::CreateTextureResource(const DirectX::TexMetadata& metadata){
	D3D12_RESOURCE_DESC desc{(D3D12_RESOURCE_DIMENSION)metadata.dimension, 0, (UINT64)metadata.width, (UINT)metadata.height, (UINT16)metadata.arraySize, (UINT16)metadata.mipLevels, metadata.format, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_NONE};
	D3D12_HEAP_PROPERTIES prop{D3D12_HEAP_TYPE_CUSTOM, D3D12_CPU_PAGE_PROPERTY_WRITE_BACK, D3D12_MEMORY_POOL_L0};
	ComPtr<ID3D12Resource> resource = nullptr;
	HRESULT hr = device->CreateCommittedResource(&prop,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&resource));
	assert(SUCCEEDED(hr));
	return resource;
}

ComPtr<ID3D12Resource> DXCommon::UploadTextureData(const ComPtr<ID3D12Resource>& texture,const DirectX::ScratchImage& mipImages){
	std::vector<D3D12_SUBRESOURCE_DATA> subresources;
	DirectX::PrepareUpload(device.Get(),mipImages.GetImages(),mipImages.GetImageCount(),mipImages.GetMetadata(),subresources);

	uint64_t intermediateSize = GetRequiredIntermediateSize(texture.Get(),0,UINT(subresources.size()));
	ComPtr<ID3D12Resource> intermediateResource = CreateBufferResource(intermediateSize);

	D3D12_RESOURCE_BARRIER b = CD3DX12_RESOURCE_BARRIER::Transition(texture.Get(),D3D12_RESOURCE_STATE_GENERIC_READ,D3D12_RESOURCE_STATE_COPY_DEST);
	commandList->ResourceBarrier(1,&b);

	UpdateSubresources(commandList.Get(),texture.Get(),intermediateResource.Get(),0,0,UINT(subresources.size()),subresources.data());

	b = CD3DX12_RESOURCE_BARRIER::Transition(texture.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_GENERIC_READ);
	commandList->ResourceBarrier(1,&b);

	return intermediateResource;
}

// --- FPS固定 ---

void DXCommon::InitializeFixFPS(){ reference_ = std::chrono::steady_clock::now(); }

void DXCommon::UpdateFixFPS(){
	const std::chrono::microseconds kMinTime(uint64_t(1000000.0f / 60.0f));
	std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
	std::chrono::microseconds elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - reference_);

	if(elapsed < kMinTime){
		while(std::chrono::steady_clock::now() - reference_ < kMinTime){
			std::this_thread::sleep_for(std::chrono::microseconds(1));
		}
	}
	reference_ = std::chrono::steady_clock::now();
}