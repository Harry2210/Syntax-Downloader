package com.syntaxdownloader.shared.storage.impl

import androidx.datastore.core.DataStore
import com.syntaxdownloader.shared.storage.DnsSettings
import com.syntaxdownloader.shared.storage.IDNSSettingsStorage
import com.syntaxdownloader.shared.util.ConfigBaseSettingsByJson
import com.syntaxdownloader.shared.util.dns.DNSOption
import com.syntaxdownloader.shared.util.dns.DnsOptionProvider
import com.syntaxdownloader.shared.util.dns.toDnsOptionOrDefault
import com.syntaxdownloader.util.singleEntryCache
import kotlinx.coroutines.flow.MutableStateFlow

class DNSStorage(
    dataStore: DataStore<DnsSettings>,
) : IDNSSettingsStorage,
    ConfigBaseSettingsByJson<DnsSettings>(dataStore),
    DnsOptionProvider {
    override val dnsSettingsFlow: MutableStateFlow<DnsSettings> = data

    val lastCachedValue = singleEntryCache<DnsSettings, DNSOption>()
    override fun getDNSOption(): DNSOption {
        return lastCachedValue.getOrCreate(dnsSettingsFlow.value) {
            it.toDnsOptionOrDefault()
        }
    }
}
