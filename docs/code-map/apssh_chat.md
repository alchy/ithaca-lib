# Mapa kódu – ithaca-lib: `apssh_chat`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_chat["apssh_chat"]
        n_include_ithaca_apssh_chat_chat_frames_h["<b>chat_frames.h</b><br/>Refusal<br/>conversationKindName()<br/>presenceStateName()<br/>byeReasonName()<br/>refusalName()<br/>parseConversationKind()<br/>parsePresenceState()<br/>parseByeReason()<br/>… +17"]:::c6
        n_include_ithaca_apssh_chat_chat_peer_h["<b>chat_peer.h</b><br/>PeerTime<br/>PeerContext<br/>PeerLimits<br/>ChatPeer<br/>Counters<br/>receive()<br/>takeOutput()<br/>tick()<br/>… +7"]:::c6
        n_include_ithaca_apssh_chat_chat_service_h["<b>chat_service.h</b><br/>parseVisibility()<br/>chatEventName()<br/>ChatSettings<br/>ConversationInfo<br/>HistoryEntry<br/>PeerInfo<br/>ChatService<br/>Options<br/>… +16"]:::c6
        n_include_ithaca_apssh_chat_chat_store_h["<b>chat_store.h</b><br/>StoredMessage<br/>MessagePosition<br/>positionOf()<br/>ConversationMeta<br/>StoredSettings<br/>CommitResult<br/>OpenReport<br/>deriveConversationKey()<br/>… +24"]:::c6
        n_src_apssh_chat_chat_frames_cpp["<b>chat_frames.cpp</b><br/>parseName()<br/>bytesOf()<br/>CborValue::bytes()<br/>readArray()<br/>readUnsigned()<br/>readText()<br/>readBool()<br/>streamLess()<br/>… +22"]:::c6
        n_src_apssh_chat_chat_peer_cpp["<b>chat_peer.cpp</b><br/>ConvState<br/>Unacked<br/>LocalTyping<br/>framed()<br/>withLength()<br/>ChatPeer<br/>authorAllowed()<br/>finishClose()<br/>… +20"]:::c6
        n_src_apssh_chat_chat_service_cpp["<b>chat_service.cpp</b><br/>steadyMs()<br/>wallMs()<br/>parseVisibility()<br/>chatEventName()<br/>ChatService<br/>Entry<br/>PeerRuntime<br/>push()<br/>… +51"]:::c6
        n_src_apssh_chat_chat_store_cpp["<b>chat_store.cpp</b><br/>LoadError<br/>putU32()<br/>getU32()<br/>readArray()<br/>readUnsigned()<br/>segmentName()<br/>utcStamp()<br/>segmentAad()<br/>… +52"]:::c6
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_chat_cpp["apssh_c_chat.cpp"]:::c4
        n_src_apssh_c_api_device_handles_h["device_handles.h"]:::c4
    end
    subgraph n_sg_apssh_chat_tests["apssh_chat-tests"]
        n_tests_apssh_chat_test_chat_frames_cpp["test_chat_frames.cpp"]:::c7
        n_tests_apssh_chat_test_chat_peer_cpp["test_chat_peer.cpp"]:::c7
        n_tests_apssh_chat_test_chat_service_cpp["test_chat_service.cpp"]:::c7
        n_tests_apssh_chat_test_chat_store_cpp["test_chat_store.cpp"]:::c7
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_cbor_h["cbor.h"]:::c8
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c8
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_src_apssh_local_ui_local_service_cpp["local_service.cpp"]:::c20
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_types_h["types.h"]:::c24
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["aead.h"]:::c41
        n_include_ithaca_crypto_hash_h["hash.h"]:::c41
        n_include_ithaca_crypto_random_h["random.h"]:::c41
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c41
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_main_cpp["main.cpp"]:::c43
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c48
        n_include_ithaca_io_private_file_h["private_file.h"]:::c48
        n_include_ithaca_io_vfs_h["vfs.h"]:::c48
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c75
    end
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_chat_chat_frames_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_chat_chat_service_h
    n_include_ithaca_apssh_chat_chat_frames_h --> n_include_ithaca_apssh_secure_types_h
    n_include_ithaca_apssh_chat_chat_frames_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_chat_chat_peer_h --> n_include_ithaca_apssh_chat_chat_store_h
    n_include_ithaca_apssh_chat_chat_service_h --> n_include_ithaca_apssh_chat_chat_peer_h
    n_include_ithaca_apssh_chat_chat_service_h --> n_include_ithaca_apssh_device_device_h
    n_include_ithaca_apssh_chat_chat_store_h --> n_include_ithaca_apssh_chat_chat_frames_h
    n_include_ithaca_apssh_chat_chat_store_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_include_ithaca_apssh_chat_chat_frames_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_include_ithaca_apssh_chat_chat_service_h
    n_src_apssh_c_api_device_handles_h --> n_include_ithaca_apssh_chat_chat_service_h
    n_src_apssh_chat_chat_frames_cpp --> n_include_ithaca_apssh_chat_chat_frames_h
    n_src_apssh_chat_chat_frames_cpp --> n_include_ithaca_apssh_codec_cbor_h
    n_src_apssh_chat_chat_frames_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_chat_chat_frames_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_chat_chat_peer_cpp --> n_include_ithaca_apssh_chat_chat_peer_h
    n_src_apssh_chat_chat_service_cpp --> n_include_ithaca_apssh_chat_chat_service_h
    n_src_apssh_chat_chat_service_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_chat_chat_service_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_chat_chat_service_cpp --> n_include_ithaca_io_private_file_h
    n_src_apssh_chat_chat_service_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_apssh_chat_chat_store_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_apssh_codec_cbor_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_crypto_aead_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_io_private_file_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_io_vfs_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_chat_chat_frames_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_chat_chat_service_h
    n_tests_apssh_chat_test_chat_frames_cpp --> n_include_ithaca_apssh_chat_chat_frames_h
    n_tests_apssh_chat_test_chat_peer_cpp --> n_include_ithaca_apssh_chat_chat_peer_h
    n_tests_apssh_chat_test_chat_service_cpp --> n_include_ithaca_apssh_chat_chat_service_h
    n_tests_apssh_chat_test_chat_store_cpp --> n_include_ithaca_apssh_chat_chat_store_h
    classDef c0 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c1 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c2 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c3 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c4 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c5 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c6 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c7 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c8 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c9 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c10 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c11 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c12 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c13 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c14 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c15 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c16 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c17 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c18 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c19 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c20 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c21 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c22 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c23 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c24 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c25 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c26 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c27 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c28 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c29 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c30 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c31 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c32 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c33 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c34 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c35 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c36 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c37 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c38 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c39 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c40 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c41 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c42 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c43 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c44 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c45 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c46 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c47 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c48 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c49 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c50 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c51 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c52 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c53 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c54 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c55 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c56 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c57 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c58 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c59 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c60 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c61 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c62 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c63 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c64 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c65 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c66 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c67 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c68 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c69 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c70 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c71 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c72 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c73 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c74 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c75 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c76 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c77 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c78 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c79 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c80 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c81 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c82 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c83 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c84 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c85 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/apssh/chat/chat_frames.h` | Ramce relace aplikace `chat` (verze 1): typy, meze, prisny kodek deterministickeho CBOR, ramovani delkou, id konverzaci a kontrola textu. | core, apssh_secure | any | `Refusal`, `conversationKindName()`, `presenceStateName()`, `byeReasonName()`, `refusalName()`, `parseConversationKind()`, `parsePresenceState()`, `parseByeReason()`, `StreamSeq`, `HelloFrame`, `SyncFrame`, `MessageFrame`, `AckFrame`, `PresenceFrame`, `TypingFrame`, `ByeFrame`, `frameTypeName()`, `encodeFrame()`, `decodeFrame()`, `withLength()`, `FrameReader`, `feed()`, `next()`, `selfConversationId()`, `isAllowedText()` |
| `include/ithaca/apssh/chat/chat_peer.h` | Automat jedne relace chatu bez I/O: hello a verze, sync po castech, okno a ack, odmitnute proudy, presence, typing, bye, meze a chyby protejsku. | – | worker | `PeerTime`, `PeerContext`, `PeerLimits`, `ChatPeer`, `Counters`, `receive()`, `takeOutput()`, `tick()`, `transportClosed()`, `storeChanged()`, `setAccountDevices()`, `setTyping()`, `state()`, `counters()`, `context()` |
| `include/ithaca/apssh/chat/chat_service.h` | Sluzba chatu nad fasadou Device: relace aplikace `chat` s vlastnimi zarizenimi uctu, synchronizace historie, fronta nedorucenych, pritomnost, udalosti frontou. | apssh_device | any | `parseVisibility()`, `chatEventName()`, `ChatSettings`, `ConversationInfo`, `HistoryEntry`, `PeerInfo`, `ChatService`, `Options`, `open()`, `start()`, `close()`, `settings()`, `handleDeviceEvent()`, `accept()`, `wake()`, `conversations()`, `history()`, `send()`, `markRead()`, `deleteConversation()`, `setTyping()`, `peers()`, `waitEvents()`, `ChatService()` |
| `include/ithaca/apssh/chat/chat_store.h` | Uloziste chatu: sifrovane segmenty historie a stav ve slozce profilu (nebo jen v pameti), souvisle rady proudu, dvoufazovy zapis, razeni, precteni a odlozeni poskozene slozky. | crypto | worker | `StoredMessage`, `MessagePosition`, `positionOf()`, `ConversationMeta`, `StoredSettings`, `CommitResult`, `OpenReport`, `deriveConversationKey()`, `deriveStateKey()`, `ChatStore`, `Options`, `exists()`, `open()`, `report()`, `ownStream()`, `deleteConversation()`, `conversations()`, `conversation()`, `have()`, `append()`, `commit()`, `find()`, `history()`, `count()`, `lastSentAt()`, `unread()`, `peerHave()`, `setPeerHave()`, `settings()`, `stateDirty()`, `setWriteFailureForTest()`, `ChatStore()` |
| `src/apssh/chat/chat_frames.cpp` | Ramce relace `chat`: jmena vyctu, kontrola mezi, koder a prisny dekoder CBOR, ramovani delkou, id konverzaci a znaky textu. | crypto, apssh_codec | any | `parseName()`, `bytesOf()`, `CborValue::bytes()`, `readArray()`, `readUnsigned()`, `readText()`, `readBool()`, `streamLess()`, `Check`, `operator()`, `Encode`, `parseHello()`, `Frame()`, `parseSync()`, `parseMessage()`, `parseAck()`, `parsePresence()`, `parseTyping()`, `parseBye()`, `frameTypeName()`, `encodeFrame()`, `decodeFrame()`, `std::move()`, `withLength()`, `FrameReader::feed()`, `FrameReader::next()`, `selfConversationId()`, `deviceConversationId()`, `isAllowedText()`, `normalizeNewlines()` |
| `src/apssh/chat/chat_peer.cpp` | Automat jedne relace chatu: kontrola ramcu a stavu, prijem davky (append, commit, ack), sync po castech, okno zprav, odmitnute proudy, casovace a bye. | – | worker | `ConvState`, `Unacked`, `LocalTyping`, `framed()`, `withLength()`, `ChatPeer`, `authorAllowed()`, `finishClose()`, `closeWith()`, `refuse()`, `enterOpen()`, `sharedConversation()`, `raiseNext()`, `ownCurrentStream()`, `checkBehind()`, `queueAck()`, `takeToken()`, `nextMessage()`, `outputQueued()`, `impl_()`, `ChatPeer::receive()`, `ChatPeer::takeOutput()`, `ChatPeer::tick()`, `ChatPeer::transportClosed()`, `ChatPeer::setPresence()`, `ChatPeer::setTyping()`, `ChatPeer::close()`, `ChatPeer::synced()` |
| `src/apssh/chat/chat_service.cpp` | Sluzba chatu: planovac odchozich relaci a prodlev, vlakno na relaci (Session <-> ChatPeer), odeslani a cteni historie, pritomnost, fronta udalosti a log. | util, io, apssh_codec, apssh_events | any | `steadyMs()`, `wallMs()`, `parseVisibility()`, `chatEventName()`, `ChatService`, `Entry`, `PeerRuntime`, `push()`, `log()`, `storeFailed()`, `accountIds()`, `record()`, `selfConversation()`, `deviceMeta()`, `sharedWith()`, `archived()`, `ensureConversations()`, `ownPresence()`, `notifyStoreChanged()`, `sessionsWith()`, `retryLater()`, `retryDoubling()`, `retryAfterError()`, `retryAfterBye()`, `handleOutputs()`, `rotateOwnStream()`, `resolveDuplicate()`, `somethingFor()`, `runSession()`, `runScheduler()`, `startSession()`, `reapFinished()`, `ChatService::Impl::startSession()`, `ChatService::Impl::reapFinished()`, `ChatService::Impl::runSession()`, `ChatService::Impl::runScheduler()`, `CallGuard`, `CallGuard()`, `lock()`, `ChatService::open()`, `ChatService::start()`, `guard()`, `ChatService::close()`, `ChatService::settings()`, `ChatService::setEnabled()`, `okStatus()`, `ChatService::setVisibility()`, `ChatService::setPresence()`, `ChatService::handleDeviceEvent()`, `ChatService::accept()`, `ChatService::wake()`, `ChatService::conversations()`, `ChatService::history()`, `ChatService::send()`, `ChatService::markRead()`, `ChatService::deleteConversation()`, `ChatService::setTyping()`, `ChatService::peers()`, `ChatService::waitEvents()` |
| `src/apssh/chat/chat_store.cpp` | Uloziste chatu: klic, sifrovany stav a segmenty (AES-256-GCM), nacteni s kontrolou, dvoufazovy zapis s navratem, odlozeni poskozene slozky. | crypto, io, util, apssh_codec | worker | `LoadError`, `putU32()`, `getU32()`, `readArray()`, `readUnsigned()`, `segmentName()`, `utcStamp()`, `segmentAad()`, `isLowerHexName()`, `makePrivateDirectories()`, `okStatus()`, `messageRecord()`, `positionOf()`, `deriveConversationKey()`, `deriveStateKey()`, `ChatStore`, `Segment`, `Snapshot`, `AuthorUse`, `Conv`, `writeFile()`, `keyOf()`, `haveOf()`, `addRecord()`, `truncate()`, `writeSegment()`, `stateValue()`, `writeState()`, `parseState()`, `loadSegments()`, `conversationFolders()`, `fileExists()`, `load()`, `createState()`, `createFresh()`, `dropStaged()`, `ChatStore::exists()`, `fs::is_directory()`, `ChatStore::open()`, `ChatStore::rotateOwnStream()`, `ChatStore::ensureConversation()`, `ChatStore::deleteConversation()`, `ChatStore::conversations()`, `ChatStore::conversation()`, `ChatStore::have()`, `ChatStore::haveAll()`, `ChatStore::append()`, `ChatStore::commit()`, `ChatStore::find()`, `ChatStore::history()`, `ChatStore::count()`, `ChatStore::last()`, `find()`, `ChatStore::lastSentAt()`, `ChatStore::unread()`, `ChatStore::markRead()`, `ChatStore::peerHave()`, `ChatStore::setPeerHave()`, `ChatStore::setSettings()`, `ChatStore::flushState()` |
