#include <iostream>
#include <memory>

#include <Windows.h>
#include <xaudio2.h>
#include <wrl/client.h>
#include "DXHelper.h"

using Microsoft::WRL::ComPtr;

#ifdef _XBOX //Big-Endian
#define fourccRIFF 'RIFF'
#define fourccDATA 'data'
#define fourccFMT 'fmt '
#define fourccWAVE 'WAVE'
#define fourccXWMA 'XWMA'
#define fourccDPDS 'dpds'
#endif

#ifndef _XBOX //Little-Endian
#define fourccRIFF 'FFIR'
#define fourccDATA 'atad'
#define fourccFMT ' tmf'
#define fourccWAVE 'EVAW'
#define fourccXWMA 'AMWX'
#define fourccDPDS 'sdpd'
#endif
HRESULT FindChunk(HANDLE hFile, DWORD fourcc, DWORD& dwChunkSize, DWORD& dwChunkDataPosition)
{
    HRESULT hr = S_OK;
    if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, 0, NULL, FILE_BEGIN))
        return HRESULT_FROM_WIN32(GetLastError());

    DWORD dwChunkType;
    DWORD dwChunkDataSize;
    DWORD dwRIFFDataSize = 0;
    DWORD dwFileType;
    DWORD bytesRead = 0;
    DWORD dwOffset = 0;

    while (hr == S_OK)
    {
        DWORD dwRead;
        if (0 == ReadFile(hFile, &dwChunkType, sizeof(DWORD), &dwRead, NULL))
            hr = HRESULT_FROM_WIN32(GetLastError());

        if (0 == ReadFile(hFile, &dwChunkDataSize, sizeof(DWORD), &dwRead, NULL))
            hr = HRESULT_FROM_WIN32(GetLastError());

        switch (dwChunkType)
        {
        case fourccRIFF:
            dwRIFFDataSize = dwChunkDataSize;
            dwChunkDataSize = 4;
            if (0 == ReadFile(hFile, &dwFileType, sizeof(DWORD), &dwRead, NULL))
                hr = HRESULT_FROM_WIN32(GetLastError());
            break;

        default:
            if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, dwChunkDataSize, NULL, FILE_CURRENT))
            return HRESULT_FROM_WIN32(GetLastError());            
        }

        dwOffset += sizeof(DWORD) * 2;

        if (dwChunkType == fourcc)
        {
            dwChunkSize = dwChunkDataSize;
            dwChunkDataPosition = dwOffset;
            return S_OK;
        }

        dwOffset += dwChunkDataSize;

        if (bytesRead >= dwRIFFDataSize)
            return S_FALSE;
    }

    return S_OK;
}

HRESULT ReadChunkData(HANDLE hFile, void* buffer, DWORD buffersize, DWORD bufferoffset)
{
    HRESULT hr = S_OK;
    if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, bufferoffset, NULL, FILE_BEGIN))
        return HRESULT_FROM_WIN32(GetLastError());
    DWORD dwRead;
    if (0 == ReadFile(hFile, buffer, buffersize, &dwRead, NULL))
        hr = HRESULT_FROM_WIN32(GetLastError());
    return hr;
}

int main()
{
    ComPtr<IXAudio2> xaudio2;
    IXAudio2MasteringVoice* voice;
    IXAudio2SourceVoice* source;

    ThrowIfFailed(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    ThrowIfFailed(XAudio2Create(&xaudio2, 0, XAUDIO2_DEFAULT_PROCESSOR));
    ThrowIfFailed(xaudio2->CreateMasteringVoice(&voice));

    const WCHAR* szFileName = L"C:/Data/BaiduNetdiskDownload/01 約束の血.wav";
    HANDLE hFile = CreateFile(szFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (INVALID_HANDLE_VALUE == hFile)
        ThrowIfFailed(HRESULT_FROM_WIN32(GetLastError()));

    if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, 0, NULL, FILE_BEGIN))
        ThrowIfFailed(HRESULT_FROM_WIN32(GetLastError()));

    DWORD dwChunkSize;
    DWORD dwChunkPosition;
    DWORD filetype;

    ThrowIfFailed(FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition));
    ThrowIfFailed(ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition));
    if (filetype != fourccWAVE)
        return -1;

    WAVEFORMATEXTENSIBLE format = { };
    XAUDIO2_BUFFER buffer = { };

    ThrowIfFailed(FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition));
    ThrowIfFailed(ReadChunkData(hFile, &format, dwChunkSize, dwChunkPosition));

    ThrowIfFailed(FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition));
    std::unique_ptr<BYTE> pDataBuffer(new BYTE[dwChunkSize]);
    ThrowIfFailed(ReadChunkData(hFile, pDataBuffer.get(), dwChunkSize, dwChunkPosition));
    CloseHandle(hFile);

    buffer.AudioBytes = dwChunkSize;
    buffer.pAudioData = pDataBuffer.get();
    buffer.Flags = XAUDIO2_END_OF_STREAM;

    ThrowIfFailed(xaudio2->CreateSourceVoice(&source, (WAVEFORMATEX*)&format));    

    ThrowIfFailed(source->SubmitSourceBuffer(&buffer));
    ThrowIfFailed(source->SetVolume(0.5));
    ThrowIfFailed(source->Start());

    Sleep(buffer.AudioBytes / format.Format.nAvgBytesPerSec * 1000
        + buffer.AudioBytes % format.Format.nAvgBytesPerSec * 1000 / format.Format.nAvgBytesPerSec);
    ThrowIfFailed(source->Stop());

    source->DestroyVoice();
    voice->DestroyVoice();
}
