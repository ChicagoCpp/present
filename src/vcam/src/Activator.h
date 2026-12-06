#pragma once

#include "Common.h"

#include <mutex>

namespace present::vcam
{
	class MediaSource;

	/// What COM creates for kSourceClsid. Frame Server asks it for the media
	/// source (ActivateObject) rather than creating the source directly.
	class Activator final : public IMFActivate, LiveObject
	{
	public:
		Activator();
		HRESULT initialize();

		// IUnknown
		STDMETHODIMP QueryInterface(REFIID riid, void** object) override;
		STDMETHODIMP_(ULONG) AddRef() override;
		STDMETHODIMP_(ULONG) Release() override;

		// IMFActivate
		STDMETHODIMP ActivateObject(REFIID riid, void** object) override;
		STDMETHODIMP ShutdownObject() override;
		STDMETHODIMP DetachObject() override;

		// IMFAttributes, passed through to m_attributes
		STDMETHODIMP GetItem(REFGUID key, PROPVARIANT* value) override { return m_attributes->GetItem(key, value); }
		STDMETHODIMP GetItemType(REFGUID key, MF_ATTRIBUTE_TYPE* type) override { return m_attributes->GetItemType(key, type); }
		STDMETHODIMP CompareItem(REFGUID key, REFPROPVARIANT value, BOOL* result) override { return m_attributes->CompareItem(key, value, result); }
		STDMETHODIMP Compare(IMFAttributes* theirs, MF_ATTRIBUTES_MATCH_TYPE type, BOOL* result) override { return m_attributes->Compare(theirs, type, result); }
		STDMETHODIMP GetUINT32(REFGUID key, UINT32* value) override { return m_attributes->GetUINT32(key, value); }
		STDMETHODIMP GetUINT64(REFGUID key, UINT64* value) override { return m_attributes->GetUINT64(key, value); }
		STDMETHODIMP GetDouble(REFGUID key, double* value) override { return m_attributes->GetDouble(key, value); }
		STDMETHODIMP GetGUID(REFGUID key, GUID* value) override { return m_attributes->GetGUID(key, value); }
		STDMETHODIMP GetStringLength(REFGUID key, UINT32* length) override { return m_attributes->GetStringLength(key, length); }
		STDMETHODIMP GetString(REFGUID key, LPWSTR value, UINT32 size, UINT32* length) override { return m_attributes->GetString(key, value, size, length); }
		STDMETHODIMP GetAllocatedString(REFGUID key, LPWSTR* value, UINT32* length) override { return m_attributes->GetAllocatedString(key, value, length); }
		STDMETHODIMP GetBlobSize(REFGUID key, UINT32* size) override { return m_attributes->GetBlobSize(key, size); }
		STDMETHODIMP GetBlob(REFGUID key, UINT8* buffer, UINT32 size, UINT32* blobSize) override { return m_attributes->GetBlob(key, buffer, size, blobSize); }
		STDMETHODIMP GetAllocatedBlob(REFGUID key, UINT8** buffer, UINT32* size) override { return m_attributes->GetAllocatedBlob(key, buffer, size); }
		STDMETHODIMP GetUnknown(REFGUID key, REFIID riid, LPVOID* object) override { return m_attributes->GetUnknown(key, riid, object); }
		STDMETHODIMP SetItem(REFGUID key, REFPROPVARIANT value) override { return m_attributes->SetItem(key, value); }
		STDMETHODIMP DeleteItem(REFGUID key) override { return m_attributes->DeleteItem(key); }
		STDMETHODIMP DeleteAllItems() override { return m_attributes->DeleteAllItems(); }
		STDMETHODIMP SetUINT32(REFGUID key, UINT32 value) override { return m_attributes->SetUINT32(key, value); }
		STDMETHODIMP SetUINT64(REFGUID key, UINT64 value) override { return m_attributes->SetUINT64(key, value); }
		STDMETHODIMP SetDouble(REFGUID key, double value) override { return m_attributes->SetDouble(key, value); }
		STDMETHODIMP SetGUID(REFGUID key, REFGUID value) override { return m_attributes->SetGUID(key, value); }
		STDMETHODIMP SetString(REFGUID key, LPCWSTR value) override { return m_attributes->SetString(key, value); }
		STDMETHODIMP SetBlob(REFGUID key, UINT8 const* buffer, UINT32 size) override { return m_attributes->SetBlob(key, buffer, size); }
		STDMETHODIMP SetUnknown(REFGUID key, IUnknown* value) override { return m_attributes->SetUnknown(key, value); }
		STDMETHODIMP LockStore() override { return m_attributes->LockStore(); }
		STDMETHODIMP UnlockStore() override { return m_attributes->UnlockStore(); }
		STDMETHODIMP GetCount(UINT32* count) override { return m_attributes->GetCount(count); }
		STDMETHODIMP GetItemByIndex(UINT32 index, GUID* key, PROPVARIANT* value) override { return m_attributes->GetItemByIndex(index, key, value); }
		STDMETHODIMP CopyAllItems(IMFAttributes* destination) override { return m_attributes->CopyAllItems(destination); }

	private:
		~Activator();

		std::atomic<ULONG> m_refs{1};
		std::mutex m_lock;
		ComPtr<IMFAttributes> m_attributes;
		ComPtr<MediaSource> m_source;
	};
} // namespace present::vcam
