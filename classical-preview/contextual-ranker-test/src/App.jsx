import React, { useState, useRef, useEffect, useMemo, useCallback } from 'react';
import { 
  Skull, Scroll, Feather, ArrowRightLeft, Download, Upload, X, Search, Globe, ChevronRight, 
  Sparkles, Flame, Clipboard, Languages, Zap, BookOpen, ChevronLeft, Plus, Volume2, Split, 
  AlignJustify, Database, Network, Trash2, Library, AlertCircle, Eye, EyeOff, 
  VolumeX, Save, RotateCcw, CheckCircle, XCircle, Quote, Keyboard, Activity, FileSpreadsheet, 
  SkipForward, Trophy, Award, AlertTriangle, BrainCircuit, Ghost, Moon, Scale, RefreshCw, Filter, Info
} from 'lucide-react';
import { initializeApp } from 'firebase/app';
import { getAuth, signInWithCustomToken, signInAnonymously, onAuthStateChanged } from 'firebase/auth';
import { getFirestore, initializeFirestore, collection, onSnapshot, doc, setDoc, deleteDoc, writeBatch, updateDoc, increment, getDocs, addDoc } from 'firebase/firestore';

/**
 * THE OCCULT SINOLOGIST & PAIN ENGINE (UNIFIED SCHEMA)
 * Master Project Specification v8.0 (Unthrottled Neural Matrix & Operations Codex)
 * Analyst: Curtis Orion
 * Theme: "Pain & Sublimation" (Rose/Zinc/Stone)
 */

// --- FIREBASE INITIALISATION ---
const firebaseConfig = JSON.parse(typeof __firebase_config !== 'undefined' ? __firebase_config : '{}');
const app = initializeApp(firebaseConfig);
const auth = getAuth(app);
let db;
try {
    db = initializeFirestore(app, {
        experimentalAutoDetectLongPolling: true,
        useFetchStreams: false
    });
} catch (err) {
    db = getFirestore(app);
}
const appId = typeof __app_id !== 'undefined' ? __app_id : 'default-app-id';
const configuredCloudArchiveId = firebaseConfig.cloudArchiveId || '';

// --- CONSTANTS ---
const VOCAB_SEPARATOR = "### VOCABULARY ###";
const REGISTER_OPTIONS = ["Formal", "Neutral", "Colloquial", "Literary"];
const normalizeRegister = (value) => REGISTER_OPTIONS.find(option => option.toLowerCase() === String(value || '').trim().toLowerCase()) || '';
const getCardRegister = (card) => normalizeRegister(card?.register) || 'Neutral';
const registerOptionList = () => REGISTER_OPTIONS.map(option => ({ label: option, value: option }));

// --- GALE-CHURCH ALIGNMENT ALGORITHM ---
const calculateCost = (len1, len2, meanRatio, variance, matchProb) => {
    if (len1 === 0 && len2 === 0) return 0;
    if (len1 === 0) return -Math.log(matchProb) + 100;
    if (len2 === 0) return -Math.log(matchProb) + 100;
    const mean = len1 * meanRatio;
    const sd = Math.sqrt(len1 * variance);
    const z = (len2 - mean) / sd;
    let probZ = Math.exp(-(z * z) / 2) / 2.5;
    if (probZ < 1e-10) probZ = 1e-10;
    return -Math.log(matchProb) - Math.log(probZ);
};

const galeChurchAlign = (sourceLines, targetLines) => {
    const PRIOR_PROBS = { "1-1": 0.89, "1-0": 0.0099, "0-1": 0.0099, "2-1": 0.089, "1-2": 0.089, "2-2": 0.011 };
    const MATCH_TYPES = [[1, 1], [1, 0], [0, 1], [2, 1], [1, 2], [2, 2]];
    const n = sourceLines.length; const m = targetLines.length;
    let totalLen1 = 0; let totalLen2 = 0;
    sourceLines.forEach(l => totalLen1 += l.length); targetLines.forEach(l => totalLen2 += l.length);
    if (totalLen1 === 0) totalLen1 = 1;
    const c = totalLen2 / totalLen1; const s2 = 6.8;
    const dist = Array(n + 1).fill(null).map(() => Array(m + 1).fill(Infinity));
    const path = Array(n + 1).fill(null).map(() => Array(m + 1).fill([0, 0]));
    dist[0][0] = 0;
    
    for (let i = 0; i <= n; i++) {
        for (let j = 0; j <= m; j++) {
            if (i === 0 && j === 0) continue;
            for (let k = 0; k < MATCH_TYPES.length; k++) {
                const [di, dj] = MATCH_TYPES[k];
                if (i - di >= 0 && j - dj >= 0) {
                    let l1 = 0; let l2 = 0;
                    for (let x = 0; x < di; x++) l1 += sourceLines[i - di + x].length;
                    for (let x = 0; x < dj; x++) l2 += targetLines[j - dj + x].length;
                    const typeKey = `${di}-${dj}`;
                    const cost = calculateCost(l1, l2, c, s2, PRIOR_PROBS[typeKey]);
                    if (dist[i - di][j - dj] + cost < dist[i][j]) { 
                        dist[i][j] = dist[i - di][j - dj] + cost; 
                        path[i][j] = [di, dj]; 
                    }
                }
            }
        }
    }
    
    const alignment = [];
    let i = n; let j = m;
    while (i > 0 || j > 0) {
        const [di, dj] = path[i][j];
        if (di === 0 && dj === 0) break;
        let srcSeg = ""; let trgSeg = "";
        for (let x = 0; x < di; x++) srcSeg += sourceLines[i - di + x] + " ";
        for (let x = 0; x < dj; x++) trgSeg += targetLines[j - dj + x] + " ";
        alignment.unshift({ sc: srcSeg.trim(), en: trgSeg.trim() });
        i -= di; j -= dj;
    }
    return alignment;
};

// --- BASE NLP ENGINE ---
const FALLBACK_SC_TC_MAP = {
    '国': '國', '会': '會', '这': '這', '说': '說', '话': '話', '为': '為', '获': '獲', '奖': '獎',
    '贝': '貝', '尔': '爾', '学': '學', '见': '見', '现': '現', '让': '讓', '坚': '堅', '义': '義',
    '个': '個', '们': '們', '来': '來', '书': '書', '门': '門', '车': '車', '马': '馬', '鸟': '鳥',
    '龙': '龍', '页': '頁', '鱼': '魚', '讲': '講', '对': '對', '当': '當', '时': '時', '后': '後',
    '发': '發', '里': '裡', '区': '區', '无': '無', '法': '法', '体': '體', '系': '係', '统': '統'
};

const FALLBACK_TC_SC_MAP = Object.entries(FALLBACK_SC_TC_MAP).reduce((acc, [sc, tc]) => {
    acc[tc] = sc;
    return acc;
}, {});

const MOCK_DICT = {
    '我': { pinyin: 'wǒ', def: 'I; me; my' },
    '是': { pinyin: 'shì', def: 'is; are; am; yes' },
    '一个': { pinyin: 'yī gè', def: 'one; a; an' },
    '讲故事': { pinyin: 'jiǎng gù shì', def: 'to tell a story' },
    '的人': { pinyin: 'de rén', def: 'person who...' }
};

// --- CSV PARSER ---
const parseCSV = (text) => {
    const rows = []; let currentRow = []; let currentCell = ''; let insideQuote = false;
    for (let i = 0; i < text.length; i++) {
        const char = text[i]; const nextChar = text[i + 1];
        if (char === '"') { if (insideQuote && nextChar === '"') { currentCell += '"'; i++; } else insideQuote = !insideQuote; } 
        else if ((char === ',' || char === '\t') && !insideQuote) { currentRow.push(currentCell.trim()); currentCell = ''; } 
        else if ((char === '\n' || char === '\r') && !insideQuote) {
            if (currentCell || currentRow.length > 0) { currentRow.push(currentCell.trim()); rows.push(currentRow); currentRow = []; currentCell = ''; }
            if (char === '\r' && nextChar === '\n') i++;
        } else { currentCell += char; }
    }
    if (currentCell || currentRow.length > 0) { currentRow.push(currentCell.trim()); rows.push(currentRow); }
    return rows;
};

// --- TSV EXPORTER (Strict 11-Column Schema) ---
const exportToTSV = (dataSet, filename) => {
    const headers = [
        "Hanzi", "Pinyin", "Meaning", "Category", "Notes", 
        "Example (CN)", "Example (EN)", "Distractors", 
        "Nuance Tip", "Register", "Monolingual Def (CN)"
    ];
    
    const rows = dataSet.map(item => {
        const cleanField = (str) => {
            if (!str) return "";
            return String(str).replace(/\r?\n|\r/g, ' ').replace(/"/g, '""');
        };

        return [
            cleanField(item.hanzi || item.term || ""),
            cleanField(item.pinyin),
            cleanField(item.meaning || item.def),
            cleanField(item.category),
            cleanField(item.notes),
            cleanField(item.example),
            cleanField(item.example_meaning),
            cleanField(item.distractors),
            cleanField(item.nuance_tip),
            cleanField(item.register),
            cleanField(item.definition_cn)
        ].join("\t");
    });

    const tsvContent = [headers.join("\t"), ...rows].join("\n");
    const blob = new Blob([tsvContent], { type: 'text/tab-separated-values;charset=utf-8;' });
    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");
    link.setAttribute("href", url);
    link.setAttribute("download", filename);
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);
    URL.revokeObjectURL(url);
};

// --- UTILS ---
const escapeRegExp = (string) => string.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');

// --- DEMO DATA ---
const DEMO_SEGMENTS = [
  { id: '1', sc: "我是一个讲故事的人。", tc: "我是一個講故事的人。", en: "I am a storyteller.", pinyin: "Wǒ shì yī gè jiǎng gù shì de rén.", category: 'Lit' },
  { id: '2', sc: "因为讲故事，我获得了诺贝尔文学奖。", tc: "因為講故事，我獲得了諾貝爾文學獎。", en: "Because of storytelling, I won the Nobel Prize in Literature.", pinyin: "Yīn wèi jiǎng gù shì, wǒ huò dé le nuò bèi ěr wén xué jiǎng.", category: 'Lit' }
];

const DEMO_MANUSCRIPT = { id: 'demo-moyan', title: 'Mo Yan: The Storyteller (Offline Demo)', date: new Date().toISOString().split('T')[0], category: 'Lit', content: DEMO_SEGMENTS };
const LOCAL_STORE_KEY = 'contextual-ranker-test-mandarin-v2';
const CLOUD_CONFIG_STORE_KEY = 'contextual-ranker-test-disabled-firebase-config';
const CLOUD_BATCH_SIZE = 20;
const CLOUD_COMMIT_TIMEOUT_MS = 90000;

const createStats = () => ({
    streak: 0,
    ease: 2.5,
    interval: 0,
    dueDate: new Date().toISOString().split('T')[0],
    lastReviewed: null,
    tags: [],
    mastery_recognition: 0,
    mastery_production: 0,
    mastery_cloze: 0,
    mastery_nuance: 0,
    mastery_mono: 0,
    clozeTarget: '',
    views_forward: 0, correct_forward: 0, incorrect_forward: 0,
    views_reverse: 0, correct_reverse: 0, incorrect_reverse: 0,
    views_cloze: 0, correct_cloze: 0, incorrect_cloze: 0,
    isMastered: false
});

const makeId = (prefix) => `${prefix}-${Date.now()}-${Math.random().toString(36).slice(2, 8)}`;
const todayKey = () => new Date().toISOString().split('T')[0];
const addDaysKey = (days) => {
    const date = new Date();
    date.setDate(date.getDate() + days);
    return date.toISOString().split('T')[0];
};
const knownCardFields = () => ({
    streak: 50,
    interval: 365,
    dueDate: addDaysKey(3650),
    lastReviewed: todayKey(),
    isMastered: true,
    mastery_recognition: 100,
    mastery_production: 100,
    mastery_cloze: 100,
    mastery_nuance: 100,
    mastery_mono: 100
});
const reactivateCardFields = () => ({
    streak: 0,
    interval: 0,
    dueDate: todayKey(),
    isMastered: false
});
const REVIEW_COUNTER_FIELDS = new Set([
    'views_forward',
    'views_reverse',
    'views_cloze',
    'correct_forward',
    'correct_reverse',
    'correct_cloze',
    'incorrect_forward',
    'incorrect_reverse',
    'incorrect_cloze'
]);

const isHeaderLikeCard = (card) => {
    const hanzi = String(card?.hanzi || card?.term || '').trim().toLowerCase();
    const pinyin = String(card?.pinyin || '').trim().toLowerCase();
    const meaning = String(card?.meaning || '').trim().toLowerCase();
    return hanzi === 'hanzi' && (pinyin === 'pinyin' || meaning === 'meaning');
};

const isReviewableCard = (card) => Boolean(card?.hanzi?.trim() && card?.meaning?.trim() && !isHeaderLikeCard(card));
const totalReviewsForCard = (card) => (card?.views_forward || 0) + (card?.views_reverse || 0) + (card?.views_cloze || 0);
const difficultyScore = (card) => {
    const misses = (card?.incorrect_forward || 0) + (card?.incorrect_reverse || 0) + (card?.incorrect_cloze || 0);
    const mastery = (card?.mastery_recognition || 0) + (card?.mastery_production || 0) + (card?.mastery_cloze || 0) + (card?.mastery_nuance || 0) + (card?.mastery_mono || 0);
    const overdue = !card?.dueDate || card.dueDate <= todayKey() ? 4 : 0;
    return misses * 4 - (card?.streak || 0) + overdue - Math.round(mastery / 50);
};

const normalizeVocabRow = (cols, fallbackCategory = 'Imported') => {
    if (!cols || cols.length < 1 || !cols[0]?.trim()) return null;
    const term = cols[0].trim();
    if (isHeaderLikeCard({ hanzi: term, pinyin: cols[1], meaning: cols[2] })) return null;
    return {
        id: makeId('card'),
        hanzi: term,
        term,
        pinyin: cols[1]?.trim() || "",
        meaning: cols[2]?.trim() || "",
        category: cols[3]?.trim() || fallbackCategory,
        notes: cols[4]?.trim() || "",
        example: cols[5]?.trim() || "",
        example_meaning: cols[6]?.trim() || "",
        distractors: cols[7]?.trim() || "",
        nuance_tip: cols[8]?.trim() || "",
        register: cols[9]?.trim() || "",
        definition_cn: cols[10]?.trim() || "",
        ...createStats()
    };
};

const readLocalStore = () => {
    try {
        const raw = localStorage.getItem(LOCAL_STORE_KEY);
        return raw ? JSON.parse(raw) : null;
    } catch (err) {
        console.warn("Local archive unreadable:", err);
        return null;
    }
};

const CLOUD_DOC_SOFT_LIMIT = 650000;
const withCloudTimeout = (promise, label = 'Cloud upload', timeoutMs = CLOUD_COMMIT_TIMEOUT_MS) => Promise.race([
    promise,
    new Promise((_, reject) => {
        setTimeout(() => reject(new Error(`${label} timed out. Check the internet connection and Firestore rules, then try again.`)), timeoutMs);
    })
]);

const splitManuscriptForCloud = (manuscript) => {
    const content = Array.isArray(manuscript.content) ? manuscript.content : [];
    const withoutContent = { ...manuscript, content: [] };
    const oneDocSize = JSON.stringify(manuscript).length;
    if (oneDocSize <= CLOUD_DOC_SOFT_LIMIT) {
        return { meta: { ...manuscript, chunked: false, chunkCount: 0, contentLength: content.length }, chunks: [] };
    }
    const chunks = [];
    let current = [];
    let currentSize = 2;
    content.forEach((segment) => {
        const segmentSize = JSON.stringify(segment).length + 1;
        if (current.length && currentSize + segmentSize > CLOUD_DOC_SOFT_LIMIT) {
            chunks.push(current);
            current = [];
            currentSize = 2;
        }
        current.push(segment);
        currentSize += segmentSize;
    });
    if (current.length) chunks.push(current);
    return {
        meta: { ...withoutContent, chunked: true, chunkCount: chunks.length, contentLength: content.length },
        chunks: chunks.map((chunk, index) => ({
            id: `${manuscript.id}__chunk__${index}`,
            parentId: manuscript.id,
            chunkIndex: index,
            content: chunk
        }))
    };
};

const assembleCloudManuscripts = (docs) => {
    const manuscripts = [];
    const chunksByParent = {};
    docs.forEach(snapshotDoc => {
        const data = snapshotDoc.data();
        if (data.parentId && typeof data.chunkIndex === 'number') {
            chunksByParent[data.parentId] = [...(chunksByParent[data.parentId] || []), data];
        } else {
            manuscripts.push(data);
        }
    });
    return manuscripts.map(manuscript => {
        if (!manuscript.chunked) return manuscript;
        const chunks = (chunksByParent[manuscript.id] || []).sort((a, b) => a.chunkIndex - b.chunkIndex);
        return { ...manuscript, content: chunks.flatMap(chunk => chunk.content || []) };
    });
};

const openLocalDb = () => new Promise((resolve, reject) => {
    if (!('indexedDB' in window)) {
        reject(new Error('IndexedDB unavailable'));
        return;
    }
    const request = indexedDB.open('contextual-ranker-test-mandarin-db', 1);
    request.onupgradeneeded = () => request.result.createObjectStore('archives');
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error || new Error('IndexedDB open failed'));
});

const readLocalStoreAsync = async () => {
    try {
        const db = await openLocalDb();
        return await new Promise((resolve, reject) => {
            const tx = db.transaction('archives', 'readonly');
            const request = tx.objectStore('archives').get(LOCAL_STORE_KEY);
            request.onsuccess = () => resolve(request.result || readLocalStore());
            request.onerror = () => reject(request.error || new Error('IndexedDB read failed'));
        });
    } catch (err) {
        return readLocalStore();
    }
};

const writeLocalStoreAsync = async (payload) => {
    try {
        const db = await openLocalDb();
        await new Promise((resolve, reject) => {
            const tx = db.transaction('archives', 'readwrite');
            tx.objectStore('archives').put(payload, LOCAL_STORE_KEY);
            tx.oncomplete = resolve;
            tx.onerror = () => reject(tx.error || new Error('IndexedDB write failed'));
        });
        try {
            localStorage.setItem(LOCAL_STORE_KEY, JSON.stringify({
                ...payload,
                library: (payload.library || []).slice(0, 3),
                cards: (payload.cards || []).slice(0, 50),
                archivedInIndexedDB: true
            }));
        } catch {}
        return true;
    } catch (err) {
        try {
            localStorage.setItem(LOCAL_STORE_KEY, JSON.stringify(payload));
            return true;
        } catch (fallbackErr) {
            console.error("Local archive write failed:", fallbackErr);
            return false;
        }
    }
};

// --- CHROMATIC GRADIENT ENGINE ---
const getStreakStyle = (streak = 0) => {
    const abs = Math.abs(streak);
    const intensity = Math.min(abs / 50, 1);
    const percent = (intensity * 100).toFixed(0);

    if (streak >= 50) return { style: { animation: 'divine-glow 2s infinite' }, className: 'font-bold text-emerald-400' };
    if (streak <= -50) return { style: { animation: 'bloody-glow 2s infinite' }, className: 'font-bold text-red-500' };

    if (streak > 0) {
        return {
            style: {
                color: `color-mix(in srgb, #10b981 ${percent}%, #a8a29e)`, 
                textShadow: `0 0 ${intensity * 12}px rgba(16,185,129,${intensity * 0.8})`
            },
            className: 'font-bold transition-colors duration-500'
        };
    } else if (streak < 0) {
        return {
            style: {
                color: `color-mix(in srgb, #ef4444 ${percent}%, #a8a29e)`,
                textShadow: `0 0 ${intensity * 12}px rgba(239,68,68,${intensity * 0.8})`
            },
            className: 'font-bold transition-colors duration-500'
        };
    }
    
    return { style: { color: '#a8a29e' }, className: 'font-bold transition-colors duration-500' }; 
};

const getStreakWatermark = (streak = 0) => {
    if (streak >= 50) return { text: "THE RAPTURE", bgClass: "text-emerald-500" };
    if (streak >= 40) return { text: "THE RADIANCE", bgClass: "text-emerald-500/50" };
    if (streak >= 20) return { text: "THE VAPOUR", bgClass: "text-emerald-500/20" };
    
    if (streak <= -50) return { text: "NECROSIS", bgClass: "text-red-600" };
    if (streak <= -40) return { text: "THE ABYSS", bgClass: "text-red-600/50" };
    if (streak <= -20) return { text: "HELL IS REPETITION", bgClass: "text-red-600/20" };
    
    return { text: null, bgClass: "" };
}


/* Classical Desk v1: isolated local archive; no dependency on Mandarin/Firebase.
   Inline component because the static Pages runner compiles only App.jsx. */
const CLASSICAL_KEY = 'contextual-ranker-test-athenaeum-v1';
const classicalGuided = {
    title: 'A question of penal reform',
    work: '法部奏核議大學士張奏虛擬死罪人犯變通辦理摺',
    locator: '光緒三十三年十月初三日奉旨依議 (1907); opening report of 張之洞’s argument, beginning 若以省併繁文之故.',
    context: 'The Ministry of Justice reports Zhang Zhidong’s objection to abolishing nominal capital sentences that were in practice commuted. This fragment is his reported argument, not the ministry’s final ruling.',
    text: '若以省併繁文之故竟除虛擬死罪之條則不獨情法不得其平',
    punctuation: '若以省併繁文之故，竟除虛擬死罪之條，則不獨情法不得其平……',
    grammar: '若 introduces a hypothetical condition; 則 introduces its consequence. 以…之故 means “for the sake of / because of …”. The authorities making the legal change are the implicit subject of 除. 情法 is the subject of 不得其平. 不獨 anticipates a further consequence in the omitted continuation.',
    modern: '如果只是為了簡化繁瑣的規定，就乾脆取消名義上判處死刑的條文，那麼不僅情理和法律無法得到公平的權衡……',
    translation: 'If, for the sake of simplifying cumbersome regulations, the provisions for nominal capital sentences were abolished altogether, then not only would the balance between circumstances and law be lost…',
    construction: '若 / 如 … 則 … (conditional → consequence)'
};
const classicalTransfer = {
    work: '法部奏議覆變通枷號並除去苛刑摺',
    locator: '光緒三十三年三月二十七日奉旨依議 (1907); referral dated 光緒三十二年十一月初三日 (1906); opening paragraph quoting 孫寶琦’s proposal, beginning 如謂脫逃堪虞.',
    context: 'The Ministry of Justice responds to Sun Baoqi’s proposal to reform cangue punishment; this clause is part of the proposal quoted by the ministry.',
    text: '如謂脫逃堪虞則各省均宜仿照天津保定設立罪犯習藝所',
    punctuation: '如謂脫逃堪虞，則各省均宜仿照天津、保定設立罪犯習藝所……',
    feedback: '如, like 若 in the first passage, introduces a hypothetical premise. 謂 has an implicit subject (someone raising an objection); 脫逃堪虞 is what that person considers a risk. 則 introduces the proposed response, with 各省 as its subject. The first passage uses this structure to warn of a consequence; the second answers a possible objection with a recommendation.',
    translation: 'If it is argued that escape is a cause for concern, then all provinces should follow the example of Tianjin and Baoding and establish workshops for prisoners to learn trades.'
};
const classicalSourceURL = passage => 'https://zh.wikisource.org/' + (passage === classicalGuided ? 'wiki/' : 'zh/') + encodeURIComponent(passage.work);
const classicalSourceNote = 'Wording checked directly against both Wikisource transcriptions on 13 December 2026 (opening paragraphs quoting the officials’ proposals); line-wrap spacing omitted. No manuscript or printed-edition collation. Punctuation and readings are editorial, not part of the transcription.';
const classicalEmpty = () => ({version:1, attempt:'', submitted:false, hints:[], saved:null, custom:null});
const classicalRead = () => {
    try {
        const raw = localStorage.getItem(CLASSICAL_KEY);
        if (raw===null) return {data:classicalEmpty(), error:'',raw:null};
        const data = archiveValidate(JSON.parse(raw));
        return {data, error:'',raw};
    } catch {
        return {data:classicalEmpty(), error:'Classical archive failed validation. Existing saved data will not be overwritten. Download the raw saved archive or restore a validated backup.',raw:undefined};
    }
};
const classicalBtn = {border:'1px solid #57534e', background:'#1c1917', color:'#f5f5f4', padding:'10px 14px', borderRadius:4, minHeight:44, maxWidth:'100%', whiteSpace:'normal'};
const classicalField = {width:'100%', padding:10, fontSize:16, minHeight:44, resize:'vertical', display:'block', margin:'5px 0 12px'};
const classicalCard = {border:'1px solid #44403c', borderRadius:6, background:'#161314', padding:'clamp(12px, 3vw, 24px)', marginBottom:16, minWidth:0};
const classicalText = {fontSize:'clamp(23px, 4vw, 32px)', lineHeight:1.9, whiteSpace:'pre-wrap', overflowWrap:'anywhere', margin:'12px 0'};
const ClassicalButton = ({children,...props}) => <button type="button" style={{...classicalBtn,opacity:props.disabled?.valueOf() ? .45 : 1}} {...props}>{children}</button>;
const ClassicalSource = ({passage}) => <div style={{fontSize:14,overflowWrap:'anywhere'}}>
    <strong>Source: </strong><a style={{color:'#fda4af',textDecoration:'underline'}} href={classicalSourceURL(passage)} target="_blank" rel="noreferrer">{passage.work}</a>
    <p>{passage.locator}</p><p style={{color:'#b8b0aa'}}>{classicalSourceNote}</p>
</div>;
const ClassicalChinese = ({children}) => <p lang="zh-Hant" className="font-cn" style={classicalText}>{children}</p>;
const classicalDownload = (text, filename) => {
    const url = URL.createObjectURL(new Blob([text], {type:'text/plain;charset=utf-8'}));
    const a = document.createElement('a'); a.href=url; a.download=filename;
    document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(url),1000);
};

/* v0.2: foundations and selected constructions use optional fields in the
   existing isolated archive. v0.1 records are not migrated or overwritten. */
const CLASSICAL_FOUNDATIONS = [
    {id:'conditional', label:'Conditional clauses · 若 / 如 … 則 …', selection:'若…則', quote:'若以省併繁文之故竟除虛擬死罪之條則不獨情法不得其平',
     explanation:'若 and 如 can introduce a hypothetical condition; 則 marks the resulting assertion or recommendation. Do not assume that every occurrence of these characters performs this function.',
     example:'若天雨則止', exampleMeaning:'If it rains, then stop.', cue:'Identify the premise and the consequence before translating either.',
     practice:'若文書未備則俟其至', answer:'If the documents are not ready, then wait for them to arrive. 若 introduces the condition, 則 the consequence; the person instructed to wait is not named.'},
    {id:'reason', label:'Giving a reason · 以 … 之故', selection:'以省併繁文之故', quote:'以省併繁文之故',
     explanation:'以 introduces the reason or motivation here. 之故 turns the preceding expression into a reason: because of, or on account of. It need not always mean an instrument.',
     example:'以道路不通之故', exampleMeaning:'Because the roads were impassable.', cue:'Locate what precedes 之故 and decide whether 以 expresses a reason or means.',
     practice:'以舟楫不足之故未能渡河', answer:'Because there were insufficient boats and oars, [they] could not cross the river. The whole phrase before 未能 is the stated reason; the subject is supplied by context.'},
    {id:'ellipsis', label:'Recovering omitted subjects', selection:'竟除虛擬死罪之條', quote:'竟除虛擬死罪之條',
     explanation:'An overt subject is not required in every clause. Here the actor of 除 is inferred from the proposal: the authorities changing the law. Context constrains the inference; it does not always settle the exact identity.',
     example:'聞報即遣使', exampleMeaning:'On hearing the report, [someone] immediately sent an envoy. The identity depends on context.', cue:'Find the verbs, then ask whose actions they describe. Do not invent a named person.',
     practice:'守令得報即遣吏查驗', answer:'The local officials received the report and immediately sent clerks to investigate. 守令 is overt before 得報 and is understood again before 遣; the clerks are the people who investigate.'}
];
const foundationById = id => CLASSICAL_FOUNDATIONS.find(x=>x.id===id);
const classicalNotebook = data => data.notebook && typeof data.notebook==='object' && !Array.isArray(data.notebook) ? data.notebook : {};
const ClassicalFoundations = ({data,persist,mode}) => {
    const notebook=classicalNotebook(data);
    const [open,setOpen]=useState(null);
    const [selected,setSelected]=useState('');
    const [draft,setDraft]=useState('');
    const [message,setMessage]=useState('');
    const [practiceId,setPracticeId]=useState('');
    const pick=(id)=>{setSelected(id);setDraft(notebook[id]?.note||'');setMessage('');};
    const save=()=>{
        if(!selected || !draft.trim())return;
        const previous=notebook[selected]||{};
        persist({notebook:{...notebook,[selected]:{...previous,note:draft.trim(),source:'justice-1907',savedAt:previous.savedAt||new Date().toISOString()}}});
        setMessage('Construction saved to notebook.');
    };
    const updatePractice=(id,patch)=>{
        const old=notebook[id];
        if(!old)return;
        persist({notebook:{...notebook,[id]:{...old,practice:{attempt:'',revealed:false,revision:'',...old.practice,...patch}}}});
    };
    const exportNotebook=()=>classicalDownload(CLASSICAL_FOUNDATIONS.filter(x=>notebook[x.id]).map(x=>{
        const item=notebook[x.id], p=item.practice||{};
        return [x.label,'Historical selection: '+x.quote,'Source: '+classicalGuided.work+' — '+classicalGuided.locator,classicalSourceURL(classicalGuided),'Personal note: '+item.note,'Constructed practice: '+x.practice,'First attempt: '+(p.attempt||''),'Revised interpretation: '+(p.revision||'')].join('\n');
    }).join('\n\n---\n\n'),'classical-construction-notebook.txt');
    if(mode==='practice'){
        const entry=foundationById(practiceId), item=notebook[practiceId], p=item?.practice||{attempt:'',revealed:false,revision:''};
        return <section style={classicalCard}>
            <h2>Construction practice</h2><p>These new sentences are constructed for practice, not historical quotations. Choose a saved item by number; its note and explanation remain hidden until feedback.</p>
            <div style={{display:'flex',gap:8,flexWrap:'wrap'}}>
                {CLASSICAL_FOUNDATIONS.filter(x=>notebook[x.id]).map((x,i)=><ClassicalButton key={x.id} aria-pressed={practiceId===x.id} onClick={()=>setPracticeId(x.id)}>Practice item {i+1}{notebook[x.id].practice?.revealed?' · completed':''}</ClassicalButton>)}
            </div>
            {!Object.keys(notebook).length && <p>Save a selection in Foundations or the guided reading first.</p>}
            {entry && item && <>
                <ClassicalChinese>{entry.practice}</ClassicalChinese>
                <label>Construction practice attempt<textarea aria-label="Construction practice attempt" rows={4} style={classicalField} value={p.attempt||''} readOnly={!!p.revealed} onChange={e=>updatePractice(entry.id,{attempt:e.target.value})}/></label>
                {!p.revealed?<ClassicalButton disabled={!p.attempt?.trim()} onClick={()=>updatePractice(entry.id,{revealed:true,reviewedAt:new Date().toISOString()})}>Reveal construction feedback</ClassicalButton>:<>
                    <h3>{entry.label}</h3><p>{entry.answer}</p><p>{entry.explanation}</p>
                    <p><strong>Historical selection: </strong><span lang="zh-Hant">{entry.quote}</span></p><p><strong>Personal note: </strong>{item.note}</p>
                    <label>Revised interpretation<textarea aria-label="Revised construction interpretation" rows={3} style={classicalField} value={p.revision||''} onChange={e=>updatePractice(entry.id,{revision:e.target.value})}/></label>
                    <p>First attempt retained. Revision is saved as you type.</p>
                </>}
            </>}
        </section>;
    }
    if(mode==='notebook')return <section style={classicalCard}>
        <h2>Personal construction notebook</h2><p>Saved by grammatical function, not by individual character.</p>
        {data.saved && <div style={{borderBottom:'1px solid #44403c',paddingBottom:12,marginBottom:12}}><strong>Original historical transfer exercise</strong><p>{data.saved.note}</p><p>{data.saved.feedback?'Completed':'Awaiting review in PAIN'}</p></div>}
        {!Object.keys(notebook).length && <p>No additional selections saved yet.</p>}
        {CLASSICAL_FOUNDATIONS.filter(x=>notebook[x.id]).map(x=><div key={x.id} style={{borderBottom:'1px solid #44403c',padding:'12px 0'}}>
            <h3>{x.label}</h3><ClassicalChinese>{x.quote}</ClassicalChinese><p>{notebook[x.id].note}</p><p>{notebook[x.id].practice?.revealed?'Practice completed':'Practice not yet completed'}</p>
            <ClassicalSource passage={classicalGuided}/>
            <ClassicalButton onClick={()=>pick(x.id)}>Edit note for {x.selection}</ClassicalButton>
        </div>)}
        {selected && <><label>Personal construction note<textarea aria-label="Personal construction note" style={classicalField} rows={3} value={draft} onChange={e=>setDraft(e.target.value)}/></label><ClassicalButton disabled={!draft.trim()} onClick={save}>Save construction note</ClassicalButton></>}
        {message && <p role="status">{message}</p>}
        {Object.keys(notebook).length>0 && <div style={{marginTop:12}}><ClassicalButton onClick={exportNotebook}>Export construction notebook (.txt)</ClassicalButton></div>}
    </section>;
    return <section style={classicalCard}>
        <h2>{mode==='selection'?'Select a construction from this passage':'Classical foundations'}</h2>
        <p>{mode==='selection'?'Choose an attested selection to record the particular difficulty.':'Three introductory patterns drawn from the guided memorial, with separately labelled constructed examples.'}</p>
        <div style={{display:'flex',flexWrap:'wrap',gap:8}}>
            {CLASSICAL_FOUNDATIONS.map(x=><ClassicalButton key={x.id} aria-pressed={selected===x.id} onClick={()=>{pick(x.id);setOpen(null);}}>{mode==='selection'?x.selection:x.label}</ClassicalButton>)}
        </div>
        {selected && <div style={{marginTop:16}}>
            <h3>{foundationById(selected).label}</h3>
            <ClassicalChinese>{foundationById(selected).quote}</ClassicalChinese>
            <ClassicalButton aria-expanded={open===selected} onClick={()=>setOpen(open===selected?null:selected)}>{open===selected?'Hide foundation explanation':'Reveal foundation explanation'}</ClassicalButton>
            {open===selected && <><p>{foundationById(selected).explanation}</p><p><strong>Constructed example (not a historical source)</strong></p><ClassicalChinese>{foundationById(selected).example}</ClassicalChinese><p>{foundationById(selected).exampleMeaning}</p><p>{foundationById(selected).cue}</p></>}
            <label>Personal construction note<textarea aria-label="Personal construction note" style={classicalField} rows={3} value={draft} onChange={e=>setDraft(e.target.value)}/></label>
            <ClassicalButton disabled={!draft.trim()} onClick={save}>Save construction note</ClassicalButton>
            {message && <p role="status">{message}</p>}
        </div>}
        {mode!=='selection' && <ClassicalSource passage={classicalGuided}/>}
    </section>;
};


/* Historical library and evidence-based local review. Original prototype records
   remain untouched. Each exercise has an append-only history of assessed attempts. */
const CLASSICAL_LIBRARY = [
    {id:'lin-1839-trade',foundation:'conditional',title:'Trade and dependence',work:'林則徐致維多利亞女王照會',locator:'1839, paragraph beginning 我天朝四海為家; passage beginning 貴國若不得此.',
     url:'https://zh.wikisource.org/w/index.php?title='+encodeURIComponent('林則徐致維多利亞女王照會')+'&oldid=2545520',
     context:'A diplomatic communication attributed to Lin Zexu, addressed to the British monarch during the opium prohibition. The preceding sentence names rhubarb, tea and silk as valuable Chinese products; the following claim about British dependence is the author’s argument, not an established economic fact.',
     text:'貴國若不得此則無以為命',punctuation:'貴國若不得此，則無以為命。',
     grammar:'若 introduces the condition; 則 introduces the result. 貴國 supplies the subject of both clauses. 此 refers to the goods named just before the excerpt. 無以 means having no means by which to do something.',
     modern:'如果貴國得不到這些物產，就沒有辦法維持生計。',translation:'If your country could not obtain these goods, it would have no means of sustaining its livelihood.',
     connection:'The original memorial warns of an unintended consequence of legal reform. This diplomatic text uses the same conditional structure to argue that Britain depends on Chinese products.'},
    {id:'yongzheng-personal-responsibility',foundation:'reason',title:'Personal responsibility in a memorial',work:'硃批諭㫖 (四庫全書本)/卷174之06',locator:'Memorial headed 奏為奏明事 near the end of 卷174之06, between the report of 張復’s dismissal and the explanation of their acquaintance.',
     url:'https://zh.wikisource.org/w/index.php?title='+encodeURIComponent('硃批諭㫖_(四庫全書本)/卷174之06')+'&oldid=777422',
     context:'An official reports that the handling of his salt-administration proposal led to imperial inquiries and the dismissal of a ministry officer. He expresses distress that the emperor has been troubled on his account. The source uses typographic brackets around 臣; these are retained here.',
     text:'但以微〈臣〉之故致於上費天心煩勞聖慮',punctuation:'但以微〈臣〉之故，致於上費天心、煩勞聖慮……',
     grammar:'以微臣之故 is a causal phrase: on account of this humble servant. 微臣 is the memorialist’s self-reference. The latter part respectfully describes trouble caused to the emperor; the precise syntactic division is editorial.',
     modern:'只是因為微臣的事情，讓皇上費心勞神。',translation:'But on account of this humble servant, the emperor has been caused trouble and concern.',
     connection:'The earlier legal memorial gives a policy motive with 以…之故. Here the same frame attributes an unwelcome consequence to the memorialist himself.'},
    {id:'maizhu-relief',foundation:'ellipsis',title:'Organising famine relief',work:'硃批諭㫖 (四庫全書本)/卷213之4',locator:'邁柱, 雍正八年十一月二十九日 (1730), following memorial introduced by 同日又, opening 奏竊〈臣〉自長沙回署.',
     url:'https://zh.wikisource.org/wiki/'+encodeURIComponent('硃批諭㫖_(四庫全書本)/卷213之4'),
     context:'The Huguang governor-general reports on refugees from flood-stricken areas. After receiving news of further refugees in Huangzhou prefecture, he describes ordering grain relief and plans to arrange their return. The transcription’s 来 and brackets around 臣 are retained.',
     text:'〈臣〉立即行司委員運穀前往各該縣按口賑恤俟来春一體咨送回籍',
     punctuation:'〈臣〉立即行司委員運穀，前往各該縣按口賑恤，俟来春一體咨送回籍。',
     grammar:'臣 is the initiating official. 行司委員 indicates directing the responsible office to appoint personnel; those personnel transport grain and administer relief. Later clauses omit explicit subjects, and the refugees are the understood people being sent home. 来 is retained from the source.',
     modern:'我立即下令有關衙門派員運送糧食，到各縣按人口賑濟，等到來年春天再統一協調送災民回鄉。',
     translation:'I immediately directed the office to appoint personnel to transport grain to the counties concerned and distribute relief per person, then arrange for the refugees to return home the following spring.',
     connection:'In the penal-reform memorial the actor of 除 is implicit. Here one overt first-person actor introduces several actions, but the actual agents and recipients of later verbs must be recovered from context.'}
];
const classicalLibraryState = data => data.libraryStudy && typeof data.libraryStudy==='object' && !Array.isArray(data.libraryStudy) ? data.libraryStudy : {};
const freshClassicalRound = () => ({attempt:'',submitted:false,hints:[],seen:[],assisted:false});
const classicalRecord = (data,id) => classicalLibraryState(data)[id] || {round:freshClassicalRound(),history:[]};
const CLASSICAL_RATINGS = [
    {id:'again',label:'Not understood yet',days:1},
    {id:'assisted',label:'Understood with assistance',days:3},
    {id:'independent',label:'Understood independently',days:7}
];
const classicalDate = value => value ? new Date(value).toLocaleDateString(undefined,{year:'numeric',month:'short',day:'numeric'}) : 'Not scheduled';

// Release audit, 13 December 2026. Check the accessible transcription, not
// a manuscript. Distinguish a direct reread, a search extract, and an unavailable page.
const SOURCE_AUDIT={
 'justice-1907':['Search extract checked','Traditional Wikisource extract matches the quotation after layout spacing is removed.'],
 'cangue-reform':['Search extract checked','Wikisource extract matches the quotation and referral context.'],
 'lin-1839-trade':['Search extract checked','Wikisource extract matches the short quotation; it overlaps the extended reading.'],
 'lin-1839-extended':['Search extract checked','Wikisource extract matches the longer quotation. Other transmitted versions differ; do not conflate them.'],
 'analects-217':['Transcription reread','Wikisource, 爲政 2.17; character forms 女 and 爲 retained.'],
 'mencius-1a7':['Transcription reread','Wikisource traditional display, 梁惠王上 7; wording matches.'],
 'xunzi-learning':['Transcription reread','Current Wikisource page agrees with the stored main text and variant 至. Pinned historical revision was not reopened.'],
 'shiji-chen-she':['Transcription reread','Wikisource traditional display, 卷48 opening biography; wording matches.'],
 'yongzheng-personal-responsibility':['Recheck outstanding','Indexed text of 卷174之06 corroborates the salt-administration memorial and the opening 但以微〈臣〉之故致於上費. The complete stored quotation has not been independently reread; verify before scholarly citation.'],
 'maizhu-relief':['Search extract checked','Unconverted transcription mirror matches the stored excerpt, including 来 and brackets around 臣. The facsimile page transcription and Shidian Guji also corroborate the passage; original scan not collated.'],
 'maizhu-1730-extended':['Search extract checked','Unconverted Wikisource mirror extract matches the full stored passage. Traditional conversion changes 来 to 來; the stored characters are retained to preserve quotation offsets.']
};
const sourceAuditText=entry=>SOURCE_AUDIT[entry.id]||['Earlier source record','This source was not rechecked in the current audit.'];
const exposureMap=data=>data.readingExposure&&typeof data.readingExposure==='object'&&!Array.isArray(data.readingExposure)?data.readingExposure:{};
const exposureRelated=id=>id==='lin-1839-trade'||id==='lin-1839-extended'?['lin-1839-trade','lin-1839-extended']:id==='maizhu-relief'||id==='maizhu-1730-extended'?['maizhu-relief','maizhu-1730-extended']:[id];
const previousExposure=(data,id)=>{
 const logged=exposureRelated(id).some(k=>!!exposureMap(data)[k]);
 const practice=exposureRelated(id).some(k=>{const x=data.extendedCorpus?.[k],y=data.libraryStudy?.[k];return !!(x?.submitted||y?.round?.submitted||y?.history?.length);});
 return logged?'Prior scholarly-reader exposure recorded':practice?'Related or previous learning record exists':'No prior exposure recorded here; novelty not established';
};
const ReadingExposureNotice=({value})=><p style={{fontSize:14,color:'#d6d3d1'}}>Familiarity: {value}. This is not a guarantee of an unseen text.</p>;
const ClassicalLibrarySource = ({entry}) => <div style={{fontSize:14,overflowWrap:'anywhere'}}>
    <p><strong>Historical transcription:</strong> <a href={entry.url} target="_blank" rel="noreferrer" style={{color:'#fda4af',textDecoration:'underline'}}>{entry.work}</a></p>
    <p>{entry.locator}</p><p style={{color:'#b8b0aa'}}>{sourceAuditText(entry)[0]} — {sourceAuditText(entry)[1]} Editorial punctuation and explanations are separate. Original scan/edition not collated.</p>
</div>;
const ClassicalLibrary = ({data,persist,mode,initialSelected=''}) => {
    const [selected,setSelected]=useState(initialSelected);
    const [assessmentNote,setAssessmentNote]=useState('');
    const [clock,setClock]=useState(Date.now());
    useEffect(()=>{const refresh=()=>setClock(Date.now());const timer=setInterval(refresh,60000);window.addEventListener('focus',refresh);return()=>{clearInterval(timer);window.removeEventListener('focus',refresh);};},[]);
    const store=classicalLibraryState(data);
    const active=CLASSICAL_LIBRARY.find(x=>x.id===selected);
    const record=active?classicalRecord(data,active.id):null;
    const round=record?.round||freshClassicalRound();
    const history=record?.history||[];
    const currentRating=round.rating;
    const enrolled=entry=>Boolean(store[entry.id]||classicalNotebook(data)[entry.foundation]||(entry.foundation==='conditional'&&data.saved));
    const entries=mode==='schedule'?CLASSICAL_LIBRARY.filter(enrolled):CLASSICAL_LIBRARY;
    const due=entry=>!store[entry.id]?.dueAt||store[entry.id].dueAt<=clock;
    const update=(entry,patch)=>persist({libraryStudy:{...store,[entry.id]:{...classicalRecord(data,entry.id),...patch}}});
    const updateRound=patch=>update(active,{round:{...round,...patch}});
    const choose=entry=>{setSelected(entry.id);setAssessmentNote('');};
    const grade=rating=>{
        if(!active||!round.submitted||!round.seen?.includes(2)||currentRating)return;
        if(rating.id==='independent'&&round.assisted)return;
        const now=Date.now(), next=now+rating.days*86400000;
        const event={at:new Date(now).toISOString(),rating:rating.id,attempt:round.attempt,hintsSeen:[...new Set(round.seen||[])],assisted:!!round.assisted,note:assessmentNote.trim(),firstExposure:history.length===0,priorExposure:round.priorExposure||'Not recorded in earlier version',dueAt:next};
        update(active,{round:{...round,rating:rating.id},history:[...history,event],dueAt:next});setClock(now);
    };
    const startRepeat=()=>{if(!currentRating||!due(active))return;update(active,{round:freshClassicalRound()});setAssessmentNote('');};
    const exportHistory=()=>classicalDownload(CLASSICAL_LIBRARY.filter(x=>store[x.id]).map(x=>{
        const r=store[x.id];
        return [x.title,x.text,x.work,x.locator,x.url,'Next review: '+classicalDate(r.dueAt),...(r.history||[]).map(h=>[h.at,h.rating,h.firstExposure?'First assessed cycle':'Repeat assessed cycle','Familiarity: '+(h.priorExposure||'Not recorded in earlier version'),'Initial reading: '+h.attempt,'Hints opened: '+h.hintsSeen.join(', '),'Assistance self-report: '+(h.assisted?'Yes':'No'),'Reflection: '+h.note].join('\n'))].join('\n');
    }).join('\n\n---\n\n'),'classical-review-history.txt');
    return <section style={classicalCard}>
        <h2>{mode==='schedule'?'Scheduled historical reviews':'Historical passage library'}</h2>
        <p>{mode==='schedule'?'Review entries appear when you save the corresponding construction or study a library passage. Dates are local; outcomes are self-assessed, not automatically graded.':'Three additional Qing passages. Read in context, keep your first interpretation, and compare separately revealable annotations.'}</p>
        {mode==='schedule' && <p role="status">{entries.filter(due).length} due · {entries.filter(x=>!due(x)).length} scheduled for later</p>}
        <div style={{display:'grid',gap:8}}>
            {entries.map((x,i)=><ClassicalButton key={x.id} aria-pressed={selected===x.id} onClick={()=>choose(x)}>
                {mode==='schedule'?'Historical review '+(i+1):x.title} · {store[x.id]?.dueAt?(due(x)?'Due now':classicalDate(store[x.id].dueAt)):'New'}
            </ClassicalButton>)}
        </div>
        {!entries.length && <p>No scheduled items yet. Save a construction or open the Historical library first.</p>}
        {active && <div style={{marginTop:18}}>
            <h3>{mode==='schedule'&&!round.submitted?'Historical reading':active.title}</h3>
            <p>{history.length===0?'First assessed cycle':'Repeat assessed cycle — this passage is familiar.'}</p>
            <ReadingExposureNotice value={round.priorExposure||previousExposure(data,active.id)}/>
            {mode==='library'&&<><p>{active.context}</p><ClassicalLibrarySource entry={active}/><p>The source link may reveal answers.</p></>}
            <ClassicalChinese>{active.text}</ClassicalChinese>
            <OfflineStudyControl kind={mode} id={active.id}/>
            <label>Historical reading attempt<textarea aria-label="Historical reading attempt" style={classicalField} rows={4} readOnly={round.submitted} value={round.attempt} onChange={e=>updateRound({attempt:e.target.value})}/></label>
            {!round.submitted?<ClassicalButton disabled={!round.attempt.trim()} onClick={()=>updateRound({submitted:true,priorExposure:previousExposure(data,active.id)})}>Record historical reading</ClassicalButton>:<>
                {mode==='schedule'&&<><p>{active.context}</p><ClassicalLibrarySource entry={active}/></>}
                {[['Editorial punctuation',active.punctuation],['Grammar and omitted subjects',active.grammar],['Modern paraphrase and translation',active.modern+' — '+active.translation+' '+active.connection]].map(([label,value],i)=><div key={label} style={{marginTop:10}}>
                    <ClassicalButton aria-expanded={round.hints.includes(i)} onClick={()=>updateRound({hints:round.hints.includes(i)?round.hints.filter(n=>n!==i):[...round.hints,i],seen:[...new Set([...(round.seen||[]),i])]})}>{round.hints.includes(i)?'Hide ':'Reveal '}{label}</ClassicalButton>
                    {round.hints.includes(i)&&<p style={{whiteSpace:'pre-wrap'}}>{value}</p>}
                </div>)}
                {!currentRating?<div style={{marginTop:18,borderTop:'1px solid #44403c',paddingTop:12}}>
                    <h3>Assess your first interpretation</h3>
                    <p>Compare with the translation first. Record how well the original attempt matched it, not how familiar the answer looks after reading it.</p>
                    <label style={{display:'block',marginBottom:8}}><input type="checkbox" checked={!!round.assisted} onChange={e=>updateRound({assisted:e.target.checked})}/> I used outside help or needed the annotations to understand the passage.</label>
                    <label>Reflection (optional)<textarea aria-label="Historical review reflection" rows={2} style={classicalField} value={assessmentNote} onChange={e=>setAssessmentNote(e.target.value)}/></label>
                    <div style={{display:'flex',flexWrap:'wrap',gap:8}}>{CLASSICAL_RATINGS.map(r=><ClassicalButton key={r.id} disabled={!round.seen?.includes(2)||(r.id==='independent'&&round.assisted)} onClick={()=>grade(r)}>{r.label} · {r.days}d</ClassicalButton>)}</div>
                </div>:<>
                    <p role="status">Assessment saved. Next review: {classicalDate(record.dueAt)}.</p>
                    <ClassicalButton disabled={!due(active)} onClick={startRepeat}>Begin next review</ClassicalButton>
                </>}
            </>}
            {history.length>0&&<details style={{marginTop:16}}><summary>Assessment history ({history.length})</summary>{history.map((h,i)=><div key={i}><p>{classicalDate(h.at)} · {CLASSICAL_RATINGS.find(r=>r.id===h.rating)?.label} · {h.firstExposure?'First assessed cycle':'Repeat'}</p><p>{h.attempt}</p>{h.note&&<p>{h.note}</p>}</div>)}</details>}
        </div>}
        {Object.keys(store).length>0&&<div style={{marginTop:16}}><ClassicalButton onClick={exportHistory}>Export historical review history (.txt)</ClassicalButton></div>}
    </section>;
};


/* v0.3: documentary dossier. A dossier stores scholarly notes independently
   of language practice, with immutable quotation anchors and explicit provenance. */
const CLASSICAL_DOSSIER = {
    id:'conditional-argument-qing',title:'Conditional argument in Qing official writing',
    question:'How does the same conditional construction support different persuasive purposes in legal reform and diplomacy?',
    passages:[
        {id:'justice-1907',title:classicalGuided.title,passage:classicalGuided,url:classicalSourceURL(classicalGuided),
         voice:'The Ministry of Justice reporting Zhang Zhidong’s argument',recipient:'The Qing throne',genre:'Memorial on penal reform, 1907',
         segments:['若','以省併繁文之故','竟除虛擬死罪之條','則不獨情法不得其平'],
         formal:'若僅為簡化繁瑣規定而取消名義上判處死刑的條文，則情理與法律恐難兼顧。',
         everyday:'如果只是為了少一些麻煩的規定，就把名義上的死刑條文取消了，情理和法律可能就很難兼顧。',
         registerNote:'The modern examples paraphrase the fragment and omit its unfinished 不獨 continuation. The formal version preserves the explicit conditional architecture; the everyday version uses a more conversational 如果…就… construction.'},
        {id:'lin-1839-trade',title:CLASSICAL_LIBRARY[0].title,passage:CLASSICAL_LIBRARY[0],url:CLASSICAL_LIBRARY[0].url,
         voice:'Lin Zexu’s diplomatic communication',recipient:'The British monarch (intended addressee)',genre:'Diplomatic correspondence, 1839',
         segments:['貴國','若不得此','則無以為命'],
         formal:'若貴國無法取得上述物產，則恐難維持生計。',
         everyday:'如果你們國家得不到這些東西，可能就很難維持生計了。',
         registerNote:'The modern examples illustrate register, not historical evidence. They soften the original categorical 無以為命 with 恐難 or 可能; do not cite them as literal translations.'}
    ],
    recall:{id:'changlai-1727-audit',work:'硃批諭㫖 (四庫全書本)/卷040',
        url:'https://zh.wikisource.org/wiki/'+encodeURIComponent('硃批諭㫖_(四庫全書本)/卷040'),
        locator:'Imperial rescript following 福建廵撫常賚’s memorial dated 雍正五年九月初二日 (1727), reporting the investigation of granary stocks; paragraph beginning 勉為之經此一番清楚之後.',
        context:'The Yongzheng emperor responds to Fujian governor Changlai’s report on the investigation of missing or misreported grain stocks. The voice is the emperor addressing the governor, rather than a memorialist addressing the throne.',
        text:'假若逞愚昩之見沽一時虚譽稍為優柔瞻顧則朕此番徹底清理之舉殊為可惜也',
        punctuation:'假若逞愚昩之見，沽一時虚譽，稍為優柔瞻顧，則朕此番徹底清理之舉，殊為可惜也。',
        translation:'If you indulge misguided views, seek momentary empty praise, and hesitate out of indecision or concern for appearances, then this thorough investigation of mine would have been a great waste.',
        feedback:'假若 introduces the hypothetical premise; 則 introduces the consequence. The governor, addressed in the preceding sentence, is the understood subject of 逞, 沽 and 瞻顧. 朕 explicitly identifies the imperial speaker; 朕此番徹底清理之舉 is the subject of the consequence. Unlike the reported legal objection or diplomatic assertion, the conditional here is an imperial admonition. Transcription variants 昩 and 虚 are retained.'}
};
const classicalDossierState = data => data.dossierStudy?.[CLASSICAL_DOSSIER.id] || {pins:[],notes:[],annotations:{},recall:{attempt:'',submitted:false,feedback:false,familiar:false,reflection:''}};
const dossierPinId=(passage,index)=>passage.id+':'+index;
const dossierNewId=()=>globalThis.crypto?.randomUUID?.() || Date.now().toString(36)+'-'+Math.random().toString(36).slice(2);
const dossierPassage=id=>CLASSICAL_DOSSIER.passages.find(x=>x.id===id);
const dossierQuote=(passage,index)=>passage.segments[index];
const DOSSIER_NOTE_TYPES=['Textual observation','Interpretation / hypothesis','Open question'];
const DossierSource=({entry})=><div style={{fontSize:14,marginTop:10}}>
    <p><strong>Document:</strong> <a href={entry.url} target="_blank" rel="noreferrer" style={{color:'#fda4af',textDecoration:'underline'}}>{entry.passage.work}</a></p>
    <p>{entry.passage.locator}</p>
    <p><strong>Speaking voice:</strong> {entry.voice}<br/><strong>Intended recipient:</strong> {entry.recipient}<br/><strong>Genre:</strong> {entry.genre}</p>
    <p style={{color:'#b8b0aa'}}>Transcription checked 13 December 2026; punctuation and interpretations are editorial. Original edition not collated.</p>
</div>;
const DossierPassageCard=({entry,store,save,compact=false})=>{
    const [active,setActive]=useState(null);
    const [draft,setDraft]=useState('');
    const [layers,setLayers]=useState([]);
    const selectedId=active===null?'':dossierPinId(entry,active);
    const pin=store.pins.find(p=>p.id===selectedId);
    const choose=i=>{setActive(i);setDraft(store.annotations[dossierPinId(entry,i)]||'');};
    const addPin=()=>{
        if(active===null||pin)return;
        save({pins:[...store.pins,{id:selectedId,passageId:entry.id,index:active,quote:dossierQuote(entry,active),source:entry.passage.work,locator:entry.passage.locator,url:entry.url,createdAt:new Date().toISOString()}]});
    };
    return <section style={{...classicalCard,padding:compact?12:classicalCard.padding}}>
        <h3>{entry.title}</h3><p>{entry.passage.context}</p><DossierSource entry={entry}/>
        <p style={{fontSize:13,color:'#a8a29e'}}>Select an exact transcription segment. Clause divisions are editorial.</p>
        <div style={{display:'flex',flexWrap:'wrap',gap:5,margin:'12px 0'}} aria-label={entry.title+' transcription segments'}>
            {entry.segments.map((seg,i)=><ClassicalButton key={i} aria-pressed={active===i} aria-label={entry.title+' segment '+(i+1)+': '+seg} onClick={()=>choose(i)}><span lang="zh-Hant" style={{fontSize:23}}>{seg}</span></ClassicalButton>)}
        </div>
        {active!==null&&<div style={{borderTop:'1px solid #44403c',paddingTop:10}}>
            <p><strong>Selected quotation:</strong> <span lang="zh-Hant">{dossierQuote(entry,active)}</span></p>
            <label>Text annotation<textarea aria-label={entry.title+' text annotation'} style={classicalField} rows={2} value={draft} onChange={e=>setDraft(e.target.value)}/></label>
            <div style={{display:'flex',gap:8,flexWrap:'wrap'}}>
                <ClassicalButton onClick={()=>save({annotations:{...store.annotations,[selectedId]:draft}})}>Save text annotation</ClassicalButton>
                <ClassicalButton disabled={!!pin} onClick={addPin}>{pin?'Evidence pinned':'Pin selected evidence'}</ClassicalButton>
            </div>
        </div>}
        {[['Editorial punctuation',entry.passage.punctuation],['Grammatical analysis',entry.passage.grammar],['Translation',entry.passage.translation]].map(([label,value],i)=><div key={i} style={{marginTop:8}}>
            <ClassicalButton aria-expanded={layers.includes(i)} onClick={()=>setLayers(layers.includes(i)?layers.filter(n=>n!==i):[...layers,i])}>{layers.includes(i)?'Hide ':'Show '}{label}</ClassicalButton>
            {layers.includes(i)&&<p style={{whiteSpace:'pre-wrap'}}>{value}</p>}
        </div>)}
    </section>;
};
const ClassicalDossier=({data,persist})=>{
    const [tab,setTab]=useState('read');
    const [reading,setReading]=useState(CLASSICAL_DOSSIER.passages[0].id);
    const [type,setType]=useState(DOSSIER_NOTE_TYPES[0]);
    const [body,setBody]=useState('');
    const [links,setLinks]=useState([]);
    const [editId,setEditId]=useState('');
    const [notice,setNotice]=useState('');
    const [recallOpen,setRecallOpen]=useState(false);
    const store=classicalDossierState(data);
    const recall=store.recall;
    const save=patch=>persist({dossierStudy:{...data.dossierStudy,[CLASSICAL_DOSSIER.id]:{...store,...patch}}});
    const saveRecall=patch=>save({recall:{...recall,...patch}});
    const resetNote=()=>{setEditId('');setBody('');setLinks([]);setType(DOSSIER_NOTE_TYPES[0]);};
    const saveNote=()=>{
        if(!body.trim()||(type!==DOSSIER_NOTE_TYPES[2]&&!links.length))return;
        const existing=store.notes.find(n=>n.id===editId);
        const note={id:existing?.id||dossierNewId(),type,text:body.trim(),pinIds:[...links],createdAt:existing?.createdAt||new Date().toISOString(),updatedAt:new Date().toISOString()};
        save({notes:existing?store.notes.map(n=>n.id===note.id?note:n):[...store.notes,note]});resetNote();setNotice('Research note saved.');
    };
    const editNote=n=>{setEditId(n.id);setType(n.type);setBody(n.text);setLinks([...n.pinIds]);setNotice('Editing existing research note.');};
    const removePin=pin=>{
        if(store.notes.some(n=>n.pinIds.includes(pin.id))){setNotice('Evidence is cited by a research note. Remove that citation first.');return;}
        save({pins:store.pins.filter(p=>p.id!==pin.id)});setLinks(links.filter(id=>id!==pin.id));setNotice('Evidence pin removed.');
    };
    const exportDossier=()=>{
        const lines=[CLASSICAL_DOSSIER.title,'Research question: '+CLASSICAL_DOSSIER.question,'Source status: verified online transcriptions, not collated with original editions.',''];
        for(const p of CLASSICAL_DOSSIER.passages){
            lines.push('DOCUMENT: '+p.title,p.passage.work,p.passage.locator,p.url,'Voice: '+p.voice,'Recipient: '+p.recipient,'TRANSCRIPTION: '+p.segments.join(''),'');
            p.segments.forEach((seg,i)=>{const annotation=store.annotations[dossierPinId(p,i)];if(annotation)lines.push('ANNOTATION ['+seg+']: '+annotation);});
        }
        lines.push('','EVIDENCE PINS');
        for(const p of store.pins)lines.push(p.id+' | '+p.quote,p.source+' — '+p.locator,p.url);
        lines.push('','RESEARCH NOTES (learner-authored, not source text)');
        for(const n of store.notes)lines.push(n.type+': '+n.text,'Evidence: '+(n.pinIds.join(', ')||'None'),'');
        lines.push('LANGUAGE RECALL (separate from research notes)','First attempt: '+recall.attempt,'Prior encounter: '+(recall.familiar?'Self-reported':'Unknown / not reported'),'Reflection: '+recall.reflection);
        if(recall.feedback)lines.push('Recall source: '+CLASSICAL_DOSSIER.recall.work,CLASSICAL_DOSSIER.recall.locator,CLASSICAL_DOSSIER.recall.url,'Recall transcription: '+CLASSICAL_DOSSIER.recall.text);
        classicalDownload(lines.join('\n'),'classical-research-dossier.txt');
    };
    return <section style={classicalCard}>
        <h2>Reading dossier · {CLASSICAL_DOSSIER.title}</h2>
        <p><strong>Research question:</strong> {CLASSICAL_DOSSIER.question}</p>
        <OfflineStudyControl kind="dossier" id={CLASSICAL_DOSSIER.id}/>
        <p style={{color:'#a8a29e'}}>{store.pins.length} evidence pins · {store.notes.length} research notes · {recall.feedback?'Recall reviewed':'Recall pending'}</p>
        <div style={{display:'flex',gap:8,flexWrap:'wrap',marginBottom:16}} aria-label="Dossier sections">
            {[['read','Read documents'],['compare','Compare passages'],['evidence','Evidence and research notes'],['recall','Dossier recall'],['register','Register bridge']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>{setTab(id);setNotice('');}}>{label}</ClassicalButton>)}
        </div>
        {tab==='read'&&<>
            <div style={{display:'flex',gap:8,flexWrap:'wrap',marginBottom:12}}>{CLASSICAL_DOSSIER.passages.map(p=><ClassicalButton key={p.id} aria-pressed={reading===p.id} onClick={()=>setReading(p.id)}>{p.title}</ClassicalButton>)}</div>
            <DossierPassageCard key={reading} entry={dossierPassage(reading)} store={store} save={save}/>
        </>}
        {tab==='compare'&&<>
            <h3>Parallel documentary reading</h3>
            <p>Compare what each author presents as a consequence, who is addressed, and what the argument seeks to accomplish. The excerpts alone do not establish the truth of either prediction.</p>
            <div style={{display:'grid',gridTemplateColumns:'repeat(auto-fit,minmax(min(100%,290px),1fr))',gap:12}}>
                {CLASSICAL_DOSSIER.passages.map(p=><DossierPassageCard key={p.id} entry={p} store={store} save={save} compact/>)}
            </div>
        </>}
        {tab==='evidence'&&<>
            <h3>Evidence pins</h3><p>Quotation text and source location are retained exactly as pinned. A pin is evidence, not a conclusion.</p>
            {!store.pins.length&&<p>No evidence pinned yet. Select a transcription segment in Read or Compare.</p>}
            {store.pins.map(p=><div key={p.id} style={{...classicalCard,padding:12}}>
                <ClassicalChinese>{p.quote}</ClassicalChinese><p>{p.source} · {p.locator}</p><a href={p.url} target="_blank" rel="noreferrer" style={{color:'#fda4af'}}>Open source</a>
                {store.annotations[p.id]&&<p><strong>Annotation:</strong> {store.annotations[p.id]}</p>}
                <div style={{marginTop:8}}><ClassicalButton aria-label={'Remove evidence '+p.quote} disabled={store.notes.some(n=>n.pinIds.includes(p.id))} onClick={()=>removePin(p)}>Remove pin</ClassicalButton></div>
            </div>)}
            <h3>Research notes</h3>
            <p>Observations and interpretations must cite at least one pin. Open questions may remain uncited. Notes are not automatically scored or treated as factual claims.</p>
            <label>Note type<select aria-label="Research note type" style={classicalField} value={type} onChange={e=>setType(e.target.value)}>{DOSSIER_NOTE_TYPES.map(t=><option key={t}>{t}</option>)}</select></label>
            <label>Research note<textarea aria-label="Research note" rows={4} style={classicalField} value={body} onChange={e=>setBody(e.target.value)}/></label>
            <fieldset style={{border:'1px solid #57534e',padding:10,marginBottom:12,minWidth:0}}><legend>Cite pinned evidence</legend>
                {store.pins.map(p=><label key={p.id} style={{display:'block',overflowWrap:'anywhere',marginBottom:6}}><input type="checkbox" checked={links.includes(p.id)} onChange={e=>setLinks(e.target.checked?[...links,p.id]:links.filter(x=>x!==p.id))}/> <span lang="zh-Hant">{p.quote}</span></label>)}
            </fieldset>
            <div style={{display:'flex',gap:8,flexWrap:'wrap'}}><ClassicalButton disabled={!body.trim()||(type!==DOSSIER_NOTE_TYPES[2]&&!links.length)} onClick={saveNote}>{editId?'Update research note':'Save research note'}</ClassicalButton>{editId&&<ClassicalButton onClick={resetNote}>Cancel editing</ClassicalButton>}</div>
            {store.notes.map(n=><div key={n.id} style={{borderTop:'1px solid #44403c',marginTop:16,paddingTop:12}}>
                <h4>{n.type}</h4><p style={{whiteSpace:'pre-wrap'}}>{n.text}</p>
                <p style={{fontSize:14}}>Evidence: {n.pinIds.map(id=>store.pins.find(p=>p.id===id)?.quote||'Missing pin').join(' · ')||'No citation'}</p>
                <div style={{display:'flex',gap:8,flexWrap:'wrap'}}><ClassicalButton onClick={()=>editNote(n)}>Edit research note</ClassicalButton><ClassicalButton onClick={()=>{save({notes:store.notes.filter(x=>x.id!==n.id)});if(editId===n.id)resetNote();setNotice('Research note removed.');}}>Delete research note</ClassicalButton></div>
            </div>)}
        </>}
        {tab==='recall'&&<>
            <h3>Apply the reading method to another document</h3>
            <p>This historical text is reserved for recall and is not used elsewhere in the preview. If you have encountered it outside the app, mark it as familiar.</p>
            {!recallOpen&&!recall.submitted&&!recall.attempt?<ClassicalButton onClick={()=>setRecallOpen(true)}>Begin dossier recall</ClassicalButton>:<>
                <ClassicalChinese>{CLASSICAL_DOSSIER.recall.text}</ClassicalChinese>
                <label>Dossier recall attempt<textarea aria-label="Dossier recall attempt" rows={4} style={classicalField} value={recall.attempt} readOnly={recall.submitted} onChange={e=>saveRecall({attempt:e.target.value})}/></label>
                <label style={{display:'block',marginBottom:12}}><input type="checkbox" disabled={recall.submitted} checked={recall.familiar} onChange={e=>saveRecall({familiar:e.target.checked})}/> I recognise this passage from an earlier encounter.</label>
                {!recall.submitted?<ClassicalButton disabled={!recall.attempt.trim()} onClick={()=>saveRecall({submitted:true,submittedAt:new Date().toISOString()})}>Record dossier recall</ClassicalButton>:<>
                    {!recall.feedback?<ClassicalButton onClick={()=>saveRecall({feedback:true})}>Reveal dossier recall feedback</ClassicalButton>:<>
                        <p>{recall.familiar?'Prior exposure reported: repeat recall.':'No prior exposure reported; novelty cannot be independently verified.'}</p>
                        <ClassicalChinese>{CLASSICAL_DOSSIER.recall.punctuation}</ClassicalChinese>
                        <p>{CLASSICAL_DOSSIER.recall.translation}</p><p>{CLASSICAL_DOSSIER.recall.feedback}</p><p>{CLASSICAL_DOSSIER.recall.context}</p><ClassicalLibrarySource entry={CLASSICAL_DOSSIER.recall}/>
                        <label>Recall reflection<textarea aria-label="Dossier recall reflection" rows={3} style={classicalField} value={recall.reflection} onChange={e=>saveRecall({reflection:e.target.value})}/></label>
                    </>}
                </>}
            </>}
        </>}
        {tab==='register'&&<>
            <h3>Classical → modern formal → everyday Mandarin</h3>
            <p>These are editorial register illustrations, not attested modern quotations or exact equivalents. Note differences in modality, rhetorical force and sentence structure.</p>
            {CLASSICAL_DOSSIER.passages.map(p=><div key={p.id} style={classicalCard}>
                <h4>{p.title}</h4><p><strong>Historical transcription</strong></p><ClassicalChinese>{p.segments.join('')}</ClassicalChinese>
                <p><strong>Modern formal paraphrase</strong></p><ClassicalChinese>{p.formal}</ClassicalChinese>
                <p><strong>Everyday paraphrase</strong></p><ClassicalChinese>{p.everyday}</ClassicalChinese><p>{p.registerNote}</p><DossierSource entry={p}/>
            </div>)}
        </>}
        {notice&&<p role="status">{notice}</p>}
        <div style={{marginTop:16}}><ClassicalButton onClick={exportDossier}>Export research dossier (.txt)</ClassicalButton></div>
    </section>;
};


/* v0.4: philological apparatus. Source transcription is immutable; readings,
   normalized display, annotations and bibliographic records are separate. */
const PHILO_PASSAGES = [
    {id:'justice-1907',title:classicalGuided.title,...classicalGuided,url:classicalSourceURL(classicalGuided)},
    {id:'cangue-reform',title:'Reform of the cangue',...classicalTransfer,url:classicalSourceURL(classicalTransfer)},
    ...CLASSICAL_LIBRARY
];
const PHILO_VARIANTS = [
    {passage:'maizhu-relief',original:'来',normalized:'來',note:'The online transcription uses 来 in 俟来春. The modern traditional display uses 來. This is a display substitution, not proof of the original manuscript’s character form.'},
    {passage:'justice-1907',original:'併',normalized:'并',note:'The source has 省併. 并 is a possible modern simplified display equivalent here, not a proposed correction; 併 is retained in the traditional reading.'}
];
const PHILO_GLOSSARY = [
    {term:'若',passage:'justice-1907',quote:'若以省併繁文之故',sense:'Introduces a hypothetical premise: if.',caution:'Elsewhere 若 can have other functions, including comparison or reference to a person.'},
    {term:'以…之故',passage:'justice-1907',quote:'以省併繁文之故',sense:'For the reason of / on account of simplifying the regulations.',caution:'Do not translate every 以 as an instrumental “by means of”.'},
    {term:'情法',passage:'justice-1907',quote:'情法不得其平',sense:'The relation between circumstances or human considerations and legal norms in this argument.',caution:'A contextual gloss, not a claim that this compound has a single universal legal definition.'},
    {term:'如',passage:'cangue-reform',quote:'如謂脫逃堪虞',sense:'Introduces a possible objection: if it is argued that…',caution:'The actor of 謂 is not explicit.'},
    {term:'習藝所',passage:'cangue-reform',quote:'設立罪犯習藝所',sense:'An institution for prisoners to learn trades or practical skills.',caution:'The exact organisation of such institutions requires additional historical sources.'},
    {term:'無以',passage:'lin-1839-trade',quote:'則無以為命',sense:'To have no means by which to sustain life.',caution:'Distinguish the construction 無以 + verb from a simple negation.'},
    {term:'微臣',passage:'yongzheng-personal-responsibility',quote:'但以微〈臣〉之故',sense:'A deferential first-person designation used by the memorialist.',caution:'Brackets around 臣 belong to the transcription convention.'},
    {term:'天心',passage:'yongzheng-personal-responsibility',quote:'費天心',sense:'In context, a respectful reference to the emperor’s mental attention.',caution:'Not a general definition for all occurrences of 天心.'},
    {term:'按口',passage:'maizhu-relief',quote:'按口賑恤',sense:'According to the number of persons; per person.',caution:'The excerpt does not specify the quantity or accounting procedure.'},
    {term:'咨送回籍',passage:'maizhu-relief',quote:'俟来春一體咨送回籍',sense:'Arrange through official communication for people to be sent back to their place of registration.',caution:'The exact administrative procedure is not recoverable from this fragment alone.'}
];
const PHILO_EMPTY=()=>({readings:{},references:[]});
const philoState=data=>data.philology&&typeof data.philology==='object'&&!Array.isArray(data.philology)?{...PHILO_EMPTY(),...data.philology}:PHILO_EMPTY();
const philoPassage=id=>PHILO_PASSAGES.find(p=>p.id===id);
const philoStripPunctuation=t=>t.replace(/[\s，。；：、？！,.!?;:…]/gu,'');
const philoValidReading=(original,reading)=>philoStripPunctuation(original)===philoStripPunctuation(reading);
const philoSafeURL=value=>{try{const u=new URL(value);return ['https:','http:'].includes(u.protocol)?u.href:'';}catch{return '';}};
const PhiloSource=({entry})=><div style={{fontSize:14}}>
    <p><strong>Source transcription:</strong> <a href={entry.url} target="_blank" rel="noreferrer" style={{color:'#fda4af'}}>{entry.work}</a></p>
    <p>{entry.locator}</p><p style={{color:'#a8a29e'}}>Online transcription checked; original edition not collated.</p>
</div>;
const PhilologicalWorkbench=({data,persist})=>{
    const [tab,setTab]=useState('variants');
    const [passageId,setPassageId]=useState('maizhu-relief');
    const [display,setDisplay]=useState(false);
    const [query,setQuery]=useState('');
    const [punctuation,setPunctuation]=useState('');
    const [interpretation,setInterpretation]=useState('');
    const [status,setStatus]=useState('');
    const [reference,setReference]=useState({title:'',author:'',year:'',locator:'',url:'',note:'',kind:'Book / article'});
    const [editing,setEditing]=useState('');
    const state=philoState(data);
    const entry=philoPassage(passageId);
    const readings=state.readings[passageId]||[];
    const variants=PHILO_VARIANTS.filter(v=>v.passage===passageId);
    const glosses=PHILO_GLOSSARY.filter(g=>[g.term,g.sense,g.quote,g.caution].join(' ').toLowerCase().includes(query.trim().toLowerCase()));
    const save=patch=>persist({philology:{...state,...patch}});
    const selectPassage=id=>{setPassageId(id);setDisplay(false);setPunctuation('');setInterpretation('');setStatus('');};
    const saveReading=()=>{
        if(!punctuation.trim()||!interpretation.trim()||!philoValidReading(entry.text,punctuation)){setStatus('Keep the exact source characters. Change only punctuation or spacing, and enter an interpretation.');return;}
        save({readings:{...state.readings,[passageId]:[...readings,{id:dossierNewId(),text:punctuation,interpretation:interpretation.trim(),at:new Date().toISOString()}]}});setPunctuation('');setInterpretation('');setStatus('Alternative reading saved without altering the source.');
    };
    const resetReference=()=>{setReference({title:'',author:'',year:'',locator:'',url:'',note:'',kind:'Book / article'});setEditing('');};
    const saveReference=e=>{
        e.preventDefault();
        if(!reference.title.trim()||!reference.locator.trim()||(reference.url.trim()&&!philoSafeURL(reference.url.trim()))){setStatus('Enter a title and locator. Optional URLs must begin with http or https.');return;}
        const previous=state.references.find(r=>r.id===editing);
        const item={...reference,id:previous?.id||dossierNewId(),title:reference.title.trim(),locator:reference.locator.trim(),url:reference.url.trim(),createdAt:previous?.createdAt||new Date().toISOString(),updatedAt:new Date().toISOString(),verified:false};
        save({references:previous?state.references.map(r=>r.id===item.id?item:r):[...state.references,item]});resetReference();setStatus('Personal reference saved; not independently verified.');
    };
    const exportWorkbench=()=>{
        const lines=['PHILOLOGICAL WORKBENCH','Source transcriptions remain unchanged. Alternative readings and personal references are learner-authored.',''];
        PHILO_PASSAGES.forEach(p=>{lines.push(p.title,p.work,p.locator,p.url,'TRANSCRIPTION: '+p.text,'EDITORIAL READING: '+p.punctuation);PHILO_VARIANTS.filter(v=>v.passage===p.id).forEach(v=>lines.push('DISPLAY VARIANT: '+v.original+' → '+v.normalized+' — '+v.note));(state.readings[p.id]||[]).forEach(r=>lines.push('PERSONAL PUNCTUATION: '+r.text,'INTERPRETATION: '+r.interpretation));lines.push('');});
        lines.push('PERSONAL BIBLIOGRAPHY (unverified entries)');
        state.references.forEach(r=>lines.push([r.kind,r.author,r.title,r.year,r.locator,r.url,r.note].filter(Boolean).join(' | ')));
        classicalDownload(lines.join('\n'),'classical-philological-workbench.txt');
    };
    return <section style={classicalCard}>
        <h2>Philological workbench</h2>
        <p>Keep the transcription, editorial reading, contextual gloss and personal interpretation distinct.</p>
        <div style={{display:'flex',gap:8,flexWrap:'wrap',marginBottom:16}}>{[['variants','Character variants'],['glossary','Contextual glossary'],['readings','Alternative readings'],['sources','Source catalogue']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>{setTab(id);setStatus('');}}>{label}</ClassicalButton>)}</div>
        {(tab==='variants'||tab==='readings')&&<><label>Philological passage<select aria-label="Philological passage" style={classicalField} value={passageId} onChange={e=>selectPassage(e.target.value)}>{PHILO_PASSAGES.map(p=><option key={p.id} value={p.id}>{p.title}</option>)}</select></label><PhiloSource entry={entry}/></>}
        {tab==='variants'&&<>
            <h3>Transcription (unaltered)</h3><ClassicalChinese>{entry.text}</ClassicalChinese>
            {variants.length?<><label style={{display:'block'}}><input type="checkbox" checked={display} onChange={e=>setDisplay(e.target.checked)}/> Show alternate character display</label>
                {display&&<><h3>Alternate display — not a transcription</h3><ClassicalChinese>{variants.reduce((t,v)=>t.split(v.original).join(v.normalized),entry.text)}</ClassicalChinese></>}
                {variants.map(v=><div key={v.original} style={{marginTop:12}}><strong>{v.original} → {v.normalized}</strong><p>{v.note}</p></div>)}</>:<p>No curated variants recorded for this excerpt. This does not establish that the source has no variants.</p>}
        </>}
        {tab==='glossary'&&<>
            <h3>Contextual historical glossary</h3><p>Curated editorial glosses tied to the attested passages; not a comprehensive dictionary or quotations from a published dictionary.</p>
            <label>Search terms or meanings<input aria-label="Search contextual glossary" value={query} onChange={e=>setQuery(e.target.value)} style={classicalField}/></label>
            <p role="status">{glosses.length} entries</p>
            {glosses.map(g=><article key={g.term} style={{borderTop:'1px solid #44403c',padding:'10px 0'}}><h3 lang="zh-Hant">{g.term}</h3><ClassicalChinese>{g.quote}</ClassicalChinese><p>{g.sense}</p><p><strong>Reading caution:</strong> {g.caution}</p><PhiloSource entry={philoPassage(g.passage)}/></article>)}
            <p>External lookup: <a href="https://www.zdic.net/" target="_blank" rel="noreferrer" style={{color:'#fda4af'}}>漢典</a> · consult the relevant sense and its historical examples independently.</p>
        </>}
        {tab==='readings'&&<>
            <h3>Unpunctuated transcription</h3><ClassicalChinese>{entry.text}</ClassicalChinese>
            <h3>Existing editorial reading</h3><ClassicalChinese>{entry.punctuation}</ClassicalChinese>
            <ClassicalButton onClick={()=>{setPunctuation(entry.punctuation);setStatus('');}}>Use editorial reading as starting point</ClassicalButton>
            <label>Alternative punctuation<textarea aria-label="Alternative punctuation" style={classicalField} rows={3} value={punctuation} onChange={e=>setPunctuation(e.target.value)}/></label>
            <label>Alternative interpretation<textarea aria-label="Alternative interpretation" style={classicalField} rows={3} value={interpretation} onChange={e=>setInterpretation(e.target.value)}/></label>
            {punctuation&&!philoValidReading(entry.text,punctuation)&&<p role="alert">Source characters differ. Only punctuation and whitespace may change.</p>}
            <ClassicalButton disabled={!punctuation.trim()||!interpretation.trim()||!philoValidReading(entry.text,punctuation)} onClick={saveReading}>Save alternative reading</ClassicalButton>
            {readings.map(r=><article key={r.id} style={{borderTop:'1px solid #44403c',padding:'12px 0'}}><h4>Personal reading</h4><ClassicalChinese>{r.text}</ClassicalChinese><p>{r.interpretation}</p><ClassicalButton onClick={()=>save({readings:{...state.readings,[passageId]:readings.filter(x=>x.id!==r.id)}})}>Remove alternative reading</ClassicalButton></article>)}
        </>}
        {tab==='sources'&&<>
            <h3>Curated source catalogue</h3>
            {PHILO_PASSAGES.map(p=><details key={p.id} style={{marginBottom:12}}><summary>{p.title} · {p.work}</summary><PhiloSource entry={p}/></details>)}
            <p>Reserved recall material is deliberately omitted from this catalogue until its exercise is opened.</p>
            <h3>Personal bibliography</h3><p>Record books, editions, articles, archival items or dictionary entries with a page or other locator. Personal entries are not automatically verified.</p>
            <form onSubmit={saveReference}>
                <label>Reference type<select aria-label="Reference type" style={classicalField} value={reference.kind} onChange={e=>setReference({...reference,kind:e.target.value})}>{['Book / article','Edition / transcription','Archival item','Dictionary entry','Other'].map(x=><option key={x}>{x}</option>)}</select></label>
                {[['title','Reference title'],['author','Author / editor'],['year','Publication year'],['locator','Page / folio / locator'],['url','Reference URL (optional)'],['note','Reference note']].map(([key,label])=><label key={key}>{label}<input aria-label={label} required={key==='title'||key==='locator'} style={classicalField} value={reference[key]} onChange={e=>setReference({...reference,[key]:e.target.value})}/></label>)}
                <div style={{display:'flex',gap:8,flexWrap:'wrap'}}><button type="submit" style={classicalBtn}>{editing?'Update personal reference':'Save personal reference'}</button>{editing&&<ClassicalButton onClick={resetReference}>Cancel reference edit</ClassicalButton>}</div>
            </form>
            {state.references.map(r=><article key={r.id} style={{borderTop:'1px solid #44403c',marginTop:12,paddingTop:12}}><h4>{r.title}</h4><p>{[r.author,r.year,r.locator].filter(Boolean).join(' · ')}</p>{philoSafeURL(r.url)&&<a href={philoSafeURL(r.url)} target="_blank" rel="noreferrer" style={{color:'#fda4af'}}>Open personal reference</a>}<p>{r.note}</p><p style={{color:'#a8a29e'}}>Learner-supplied · unverified</p><div style={{display:'flex',gap:8,flexWrap:'wrap'}}><ClassicalButton onClick={()=>{setEditing(r.id);setReference({title:r.title,author:r.author,year:r.year,locator:r.locator,url:r.url,note:r.note,kind:r.kind});}}>Edit personal reference</ClassicalButton><ClassicalButton onClick={()=>{save({references:state.references.filter(x=>x.id!==r.id)});if(editing===r.id)resetReference();}}>Remove personal reference</ClassicalButton></div></article>)}
        </>}
        {status&&<p role="status">{status}</p>}
        <div style={{marginTop:16}}><ClassicalButton onClick={exportWorkbench}>Export philological workbench (.txt)</ClassicalButton></div>
    </section>;
};


/* v0.4.1: local user-created dossiers and bibliographic study routes.
   Private passages, references, and annotations are never sent to a server. */
const personalDossiers=data=>Array.isArray(data.personalDossiers)?data.personalDossiers:[];
const personalDossierDraft=()=>({title:'',question:''});
const personalPassageDraft=()=>({title:'',source:'',locator:'',url:'',text:'',context:''});
const REFERENCE_GUIDES=[
 {title:'Introduction to Classical Chinese',author:'Kai Vogelsang',year:'2021',focus:'Systematic grammar and progression from basic structures to more complex texts.'},
 {title:'Outline of Classical Chinese Grammar',author:'Edwin G. Pulleyblank',year:'1995',focus:'Reference grammar for function words, syntax and construction-level analysis.'},
 {title:'A New Practical Primer of Literary Chinese',author:'Paul F. Rouzer',year:'2007',focus:'Guided reading, grammar explanations and reading practice.'},
 {title:'An Introduction to Literary Chinese',author:'Michael A. Fuller',year:'2004',focus:'Reading practice supported by grammatical and lexical explanations.'},
 {title:'Classical Chinese for Everyone',author:'Bryan W. Van Norden',year:'2019',focus:'Accessible introductory practice and foundational reading.'},
 {title:'Du’s Handbook of Classical Chinese Grammar',author:'Archie Barnes, Don Starr, Graham Ormerod',year:'2009',focus:'Reference consultation for grammatical constructions.'},
 {title:'古代汉语虚词词典',author:'中国社会科学院语言研究所古代汉语研究室',year:'1999',focus:'Chinese-language reference for historical function words.'},
 {title:'古代汉语',author:'王力主编',year:'1962',focus:'Chinese-language study of historical texts and linguistic features.'},
 {title:'古代汉语',author:'郭锡良等',year:'1983',focus:'Additional Chinese-language instructional readings and linguistic reference.'},
 {title:'Classical Chinese: A Basic Reader',author:'Naiying Yuan, Haitao Tang, James Geiss',year:'',focus:'Texts, glossaries and analyses for reading practice.'},
 {title:'Literary Chinese by the Inductive Method',author:'Herlee Glessner Creel',year:'1960',focus:'Inductive practice from readings.'}
];
const PersonalDossierDesk=({data,persist,initialSelected=''})=>{
 const [selected,setSelected]=useState(initialSelected);
 const [draft,setDraft]=useState(personalDossierDraft);
 const [passage,setPassage]=useState(personalPassageDraft);
 const [active,setActive]=useState('');
 const [tab,setTab]=useState('read');
 const [quote,setQuote]=useState('');
 const [annotation,setAnnotation]=useState('');
 const [note,setNote]=useState('');
 const [noteType,setNoteType]=useState(DOSSIER_NOTE_TYPES[0]);
 const [pinIds,setPinIds]=useState([]);
 const [refId,setRefId]=useState('');
 const [status,setStatus]=useState('');
 const dossiers=personalDossiers(data);
 const d=dossiers.find(x=>x.id===selected);
 const p=d?.passages.find(x=>x.id===active);
 const refs=philoState(data).references;
 const save=patch=>persist({personalDossiers:dossiers.map(x=>x.id===selected?{...x,...patch}:x)});
 const select=id=>{setSelected(id);setActive('');setTab('read');setPassage(personalPassageDraft());setQuote('');setAnnotation('');setNote('');setPinIds([]);setRefId('');setStatus('');};
 const create=e=>{e.preventDefault();if(!draft.title.trim()||!draft.question.trim())return;const item={id:dossierNewId(),title:draft.title.trim(),question:draft.question.trim(),passages:[],pins:[],notes:[],references:[]};persist({personalDossiers:[...dossiers,item]});setDraft(personalDossierDraft());select(item.id);};
 const addPassage=e=>{e.preventDefault();if(!passage.title.trim()||!passage.source.trim()||!passage.locator.trim()||!passage.text.trim()||(passage.url.trim()&&!philoSafeURL(passage.url.trim())))return;
 const item={...passage,id:dossierNewId(),title:passage.title.trim(),source:passage.source.trim(),locator:passage.locator.trim(),url:passage.url.trim(),status:'learner-supplied; not independently verified'};save({passages:[...d.passages,item]});setPassage(personalPassageDraft());setActive(item.id);setQuote('');setAnnotation('');setStatus('Passage added; transcription preserved exactly.');};
 const pin=()=>{if(!p||!quote.trim()||!p.text.includes(quote)||!annotation.trim())return;const start=p.text.indexOf(quote);if(p.text.indexOf(quote,start+1)!==-1){setStatus('This quotation occurs more than once. Select a longer, unique segment.');return;}const item={id:dossierNewId(),passageId:p.id,quote,start,end:start+quote.length,annotation:annotation.trim(),source:p.source,locator:p.locator,url:p.url};save({pins:[...d.pins,item]});setQuote('');setAnnotation('');setStatus('Evidence pinned with exact source offset.');};
 const addNote=()=>{if(!note.trim()||(noteType!==DOSSIER_NOTE_TYPES[2]&&!pinIds.length))return;save({notes:[...d.notes,{id:dossierNewId(),type:noteType,text:note.trim(),pinIds:[...pinIds]}]});setNote('');setPinIds([]);setStatus('Research note saved.');};
 const attach=()=>{const r=refs.find(x=>x.id===refId);if(!r||d.references.some(x=>x.id===r.id))return;save({references:[...d.references,{...r}]});setRefId('');setStatus('Reference snapshot attached.');};
 const exportD=()=>{const lines=[d.title,'RESEARCH QUESTION: '+d.question,'All personal passages and references are learner-supplied; not independently verified.',''];d.passages.forEach(x=>lines.push('PASSAGE '+x.id,x.title,x.source,x.locator,x.url,'CONTEXT: '+x.context,'TRANSCRIPTION:',x.text,''));lines.push('EVIDENCE');d.pins.forEach(x=>lines.push(x.id+' | '+x.passageId+' | UTF-16 offsets '+x.start+'–'+x.end,x.quote,x.source+' — '+x.locator,x.url,'ANNOTATION: '+x.annotation));lines.push('RESEARCH NOTES');d.notes.forEach(x=>lines.push(x.type+': '+x.text,'Evidence: '+x.pinIds.join(', ')));lines.push('REFERENCE SNAPSHOTS');d.references.forEach(x=>lines.push([x.author,x.title,x.year,x.locator,x.url,x.note].filter(Boolean).join(' | ')));classicalDownload(lines.join('\n'),'personal-reading-dossier.txt');};
 return <section style={classicalCard}><h2>Personal reading dossiers</h2><p>Create your own documentary collection. Everything stays in the local preview archive; personal sources are not independently verified.</p>
 <label>Open personal dossier<select aria-label="Open personal dossier" style={classicalField} value={selected} onChange={e=>select(e.target.value)}><option value="">Choose a dossier</option>{dossiers.map(x=><option key={x.id} value={x.id}>{x.title}</option>)}</select></label>
 <details open={!d}><summary>Create a dossier</summary><form onSubmit={create}><label>Dossier title<input required aria-label="Dossier title" style={classicalField} value={draft.title} onChange={e=>setDraft({...draft,title:e.target.value})}/></label><label>Dossier research question<textarea required aria-label="Dossier research question" style={classicalField} value={draft.question} onChange={e=>setDraft({...draft,question:e.target.value})}/></label><button type="submit" style={classicalBtn}>Create personal dossier</button></form></details>
 {d&&<><h3>{d.title}</h3><p>{d.question}</p><p>{d.passages.length} passages · {d.pins.length} pins · {d.notes.length} notes · {d.references.length} references</p><OfflineStudyControl kind="personal" id={d.id}/>
 <div style={{display:'flex',gap:8,flexWrap:'wrap',marginBottom:14}}>{[['read','Read personal passages'],['compare','Compare personal passages'],['notes','Personal research notes'],['refs','Dossier references']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>{setTab(id);setStatus('');}}>{label}</ClassicalButton>)}</div>
 {tab==='read'&&<><details><summary>Import a passage</summary><form onSubmit={addPassage}>{[['title','Imported passage title'],['source','Imported source title'],['locator','Imported source locator'],['url','Imported source URL'],['context','Imported context'],['text','Imported transcription']].map(([key,label])=><label key={key}>{label}{key==='text'||key==='context'?<textarea required={key==='text'} aria-label={label} rows={key==='text'?5:3} style={classicalField} value={passage[key]} onChange={e=>setPassage({...passage,[key]:e.target.value})}/>:<input required={['title','source','locator'].includes(key)} aria-label={label} style={classicalField} value={passage[key]} onChange={e=>setPassage({...passage,[key]:e.target.value})}/>}</label>)}<button type="submit" disabled={!!passage.url.trim()&&!philoSafeURL(passage.url.trim())} style={classicalBtn}>Add imported passage</button></form></details>
 <label>Read imported passage<select aria-label="Read imported passage" style={classicalField} value={active} onChange={e=>{setActive(e.target.value);setQuote('');setAnnotation('');}}><option value="">Choose a passage</option>{d.passages.map(x=><option key={x.id} value={x.id}>{x.title}</option>)}</select></label>
 {p&&<><h4>{p.title}</h4><p>{p.source} · {p.locator}</p><p>{p.context}</p><ClassicalChinese>{p.text}</ClassicalChinese><p>Copy an exact, uniquely occurring segment from the transcription.</p><label>Exact quotation<textarea aria-label="Personal exact quotation" style={classicalField} value={quote} onChange={e=>setQuote(e.target.value)}/></label><label>Evidence annotation<textarea aria-label="Personal evidence annotation" style={classicalField} value={annotation} onChange={e=>setAnnotation(e.target.value)}/></label><ClassicalButton disabled={!quote.trim()||!p.text.includes(quote)||!annotation.trim()} onClick={pin}>Pin personal evidence</ClassicalButton></>}</>}
 {tab==='compare'&&<><h3>Parallel personal texts</h3><div style={{display:'grid',gridTemplateColumns:'repeat(auto-fit,minmax(min(100%,280px),1fr))',gap:8}}>{d.passages.map(x=><article key={x.id} style={{...classicalCard,padding:12}}><h4>{x.title}</h4><p>{x.source} · {x.locator}</p><ClassicalChinese>{x.text}</ClassicalChinese><p>{x.context}</p></article>)}</div></>}
 {tab==='notes'&&<><h3>Pinned personal evidence</h3>{d.pins.map(x=><article key={x.id}><ClassicalChinese>{x.quote}</ClassicalChinese><p>{x.source} · {x.locator} — {x.annotation}</p></article>)}<label>Personal note type<select aria-label="Personal note type" style={classicalField} value={noteType} onChange={e=>setNoteType(e.target.value)}>{DOSSIER_NOTE_TYPES.map(x=><option key={x}>{x}</option>)}</select></label><label>Personal research note<textarea aria-label="Personal research note" style={classicalField} value={note} onChange={e=>setNote(e.target.value)}/></label>{d.pins.map(x=><label key={x.id} style={{display:'block'}}><input type="checkbox" checked={pinIds.includes(x.id)} onChange={e=>setPinIds(e.target.checked?[...pinIds,x.id]:pinIds.filter(i=>i!==x.id))}/> {x.quote}</label>)}<ClassicalButton disabled={!note.trim()||(noteType!==DOSSIER_NOTE_TYPES[2]&&!pinIds.length)} onClick={addNote}>Save personal research note</ClassicalButton>{d.notes.map(x=><article key={x.id} style={{borderTop:'1px solid #44403c',marginTop:10}}><h4>{x.type}</h4><p>{x.text}</p><p>Evidence: {x.pinIds.map(id=>d.pins.find(y=>y.id===id)?.quote).join(' · ')||'None'}</p></article>)}</>}
 {tab==='refs'&&<><h3>Attach a personal bibliography entry</h3><p>Create entries in the Philological workbench source catalogue first. A snapshot retains the original locator even if the catalogue changes.</p><select aria-label="Attach reference" style={classicalField} value={refId} onChange={e=>setRefId(e.target.value)}><option value="">Choose a reference</option>{refs.filter(x=>!d.references.some(y=>y.id===x.id)).map(x=><option key={x.id} value={x.id}>{x.title} — {x.locator}</option>)}</select><ClassicalButton disabled={!refId} onClick={attach}>Attach reference snapshot</ClassicalButton>{d.references.map(x=><article key={x.id}><h4>{x.title}</h4><p>{x.author} · {x.locator}</p>{philoSafeURL(x.url)&&<a href={philoSafeURL(x.url)} target="_blank" rel="noreferrer">Open personal reference</a>}</article>)}</>}
 <div style={{marginTop:14}}><ClassicalButton onClick={exportD}>Export personal dossier (.txt)</ClassicalButton></div></>}
 {status&&<p role="status">{status}</p>}</section>;
};
const ReferenceStudyDesk=({data,persist})=>{
 const [index,setIndex]=useState('0');const [locator,setLocator]=useState('');const [url,setUrl]=useState('');const [note,setNote]=useState('');const [status,setStatus]=useState('');
 const guide=REFERENCE_GUIDES[Number(index)];const refs=philoState(data).references;
 const save=e=>{e.preventDefault();if(!guide||!locator.trim()||!note.trim()||(url.trim()&&!philoSafeURL(url.trim())))return;const item={id:dossierNewId(),kind:'Book / article',title:guide.title,author:guide.author,year:guide.year,locator:locator.trim(),url:url.trim(),note:note.trim(),verified:false,createdAt:new Date().toISOString(),updatedAt:new Date().toISOString()};persist({philology:{...philoState(data),references:[...refs,item]}});setLocator('');setUrl('');setNote('');setStatus('Reference study note added to the personal bibliography.');};
 return <section style={classicalCard}><h2>Reference study desk</h2><p>Bibliographic study routes for grammar, particles and guided reading. These are title-level recommendations, not extracted book content or verified page references. Use your own copy and enter the actual page or section and your own paraphrase. Private file links remain local.</p>
 <label>Reference work<select aria-label="Reference work" style={classicalField} value={index} onChange={e=>{setIndex(e.target.value);setStatus('');}}>{REFERENCE_GUIDES.map((g,i)=><option key={i} value={String(i)}>{g.author} — {g.title}</option>)}</select></label>
 <h3>{guide.title}</h3><p>{guide.author} {guide.year}</p><p>{guide.focus}</p><form onSubmit={save}><label>Consulted page or section<input required aria-label="Consulted page or section" style={classicalField} value={locator} onChange={e=>setLocator(e.target.value)}/></label><label>Private reference URL (optional)<input aria-label="Private reference URL" style={classicalField} value={url} onChange={e=>setUrl(e.target.value)}/></label><label>Your reference paraphrase<textarea required aria-label="Your reference paraphrase" style={classicalField} rows={4} value={note} onChange={e=>setNote(e.target.value)}/></label><button type="submit" disabled={!!url.trim()&&!philoSafeURL(url.trim())} style={classicalBtn}>Save reference study note</button></form>{status&&<p role="status">{status}</p>}</section>;
};


/* v0.4.2: original curriculum exercises with checked reading references.
   Completion means the learning cycle was recorded, not certified proficiency. */
const CURRICULUM = [
 {id:'clause',title:'Clause structure and word function',track:'foundation',requires:[],refs:['Vogelsang (2021), lesson 1, §§1.2–1.4, pp. 5–13','Van Norden (2019), §2.3.2, p. 12'],
  prompt:'Find the actor, action and object. Explain what each element does in this sentence.',text:'吏讀書',hint:'讀 is the action; ask who reads and what is read.',answer:'吏 is the subject, 讀 the verbal predicate, 書 the object: the clerk reads a document or book. Context determines the sense of 書.',
  transfer:'客問吏',transferAnswer:'The guest asks the clerk. 客 is the subject, 問 the predicate, 吏 the object.'},
 {id:'predication',title:'Nominal and verbal predication',track:'foundation',requires:['clause'],refs:['Vogelsang (2021), lesson 3, §§3.1–3.3, pp. 31–35; lesson 4, §§4.1–4.3, pp. 41–45','Van Norden (2019), §§1.3.3, 6.3.4, pp. 4, 46'],
  prompt:'Compare the two statements. Identify what is predicated and how it is negated.',text:'此良馬也　此非良馬',hint:'The predicate is a noun phrase; do not require a modern copula.',answer:'This is a fine horse; this is not a fine horse. 非 negates the nominal assertion; 也 marks the first statement as a nominal assertion in this context.',
  transfer:'馬不行',transferAnswer:'The horse does not go. 行 is verbal, and 不 negates it; this is not the nominal pattern 非.'},
 {id:'nominal',title:'Modifiers and nominalization',track:'foundation',requires:['clause','predication'],refs:['Vogelsang (2021), lesson 6, §§6.2–6.3, pp. 68–73','Van Norden (2019), §§3.3.5, 7.3.6, pp. 21, 63'],
  prompt:'Identify the head of the first phrase and what the second phrase refers to.',text:'吏之書　讀書者',hint:'The first contains a modifier before 之; the second refers to a person by their activity.',answer:'吏之書 is the clerk’s document/book; 讀書者 is a person who reads books. Here 之 links a modifier and head; 者 turns a verbal expression into a nominal one.',
  transfer:'守門者',transferAnswer:'A person who guards the gate. 守門 is the activity, 者 makes the expression refer to its performer.'},
 {id:'particles',title:'Particles in context: 之 and 以',track:'foundation',requires:['clause','nominal'],refs:['Vogelsang (2021), lesson 6, §6.2, p. 68; lessons 8–9, pp. 91–109','Van Norden (2019), §§4.3.2, 6.3.6–6.3.7, pp. 28, 48–49'],
  prompt:'Compare the grammatical roles of 之 in each sentence and of 以 in the third.',text:'吏之書　吏讀之　以筆書之',hint:'An occurrence after a verb may be a pronoun; an occurrence before a noun may link a modifier.',answer:'吏之書: the clerk’s document. 吏讀之: the clerk reads it. 以筆書之: [someone] writes it with a brush; 以 introduces the instrument.',
  transfer:'以舟渡河',transferAnswer:'Cross the river by boat. 以 introduces the means, not necessarily the reason. The subject is implicit.'},
 {id:'relations',title:'Clause relations and omitted actors',track:'foundation',requires:['particles'],refs:['Vogelsang (2021), lesson 15, §15.4, pp. 172–175; lesson 16, §§16.2–16.5, pp. 180–186','Van Norden (2019), §§5.3.3, 9.3.4, pp. 37, 82'],
  prompt:'Separate the premise from the consequence and identify the understood actor.',text:'若門閉則止',hint:'若 establishes the condition; 則 introduces what follows from it.',answer:'If the gate is closed, then stop. 門 is the subject of 閉; the person expected to stop is not named. 則 can have other functions in other contexts.',
  transfer:'雖雨猶行',transferAnswer:'Although it rains, [someone] still travels. 雖 introduces a concession rather than a hypothetical condition.'},
 {id:'qing',title:'Qing documentary reading',track:'documentary',requires:['relations'],refs:['Vogelsang (2021), Focus 1, p. 14; lesson 15, §15.4, pp. 172–175 (comparative grammar, not a Qing grammar)','Rouzer (2007), Unit 1 introduction (reading through political and administrative context)'],
  prompt:'Apply the grammar to this attested Qing passage. Which actor is explicit, and what is the rhetorical function of the condition?',text:classicalTransfer.text,hint:'Separate the objection from the recommended response; recover the speaker from documentary context.',answer:classicalTransfer.feedback,source:classicalTransfer,
  transfer:CLASSICAL_LIBRARY[0].text,transferAnswer:CLASSICAL_LIBRARY[0].grammar+' '+CLASSICAL_LIBRARY[0].connection,transferSource:CLASSICAL_LIBRARY[0]}
];
const curriculumRecords=data=>data.curriculum&&typeof data.curriculum==='object'&&!Array.isArray(data.curriculum)?data.curriculum:{};
const curriculumFresh=()=>({attempt:'',submitted:false,hint:false,hintSeen:false,feedback:false,transfer:'',transferSubmitted:false,transferFeedback:false,reflection:'',rating:'',completedAt:''});
const CurriculumDesk=({data,persist})=>{
 const [selected,setSelected]=useState('clause');
 const [showRefs,setShowRefs]=useState(false);
 const records=curriculumRecords(data);
 const unit=CURRICULUM.find(x=>x.id===selected);
 const done=id=>!!records[id]?.completedAt;
 const missing=unit.requires.filter(id=>!done(id));
 const record={...curriculumFresh(),...records[selected]};
 const save=patch=>persist({curriculum:{...records,[selected]:{...record,...patch}}});
 const complete=rating=>{if(!record.transferFeedback||!record.reflection.trim()||record.completedAt)return;save({rating,completedAt:new Date().toISOString()});};
 const exportProgress=()=>classicalDownload(['CLASSICAL CHINESE CURRICULUM','Completion means a recorded learning cycle, not proven proficiency.','',...CURRICULUM.flatMap(u=>{const r=records[u.id];return [u.title+' — '+(r?.completedAt?'Completed':'Incomplete'),...u.refs.map(x=>'Reference: '+x),...(r?['Initial attempt: '+(r.attempt||''),'Hint consulted: '+(r.hintSeen?'Yes':'No'),'Second attempt: '+(r.transfer||''),'Self-assessment: '+(r.rating||''),'Reflection: '+(r.reflection||'')]:[]),''];})].join('\n'),'classical-curriculum-progress.txt');
 return <section style={classicalCard}>
 <h2>Classical curriculum</h2><p>Work from sentence structure to historical documentary reading. The learning sequence is an original synthesis, not a reproduction of a textbook. All early-track sentences are constructed instructional examples, not ancient quotations.</p>
 <p role="status">{CURRICULUM.filter(x=>done(x.id)).length} of {CURRICULUM.length} learning cycles completed</p>
 <progress aria-label="Curriculum completion" max={CURRICULUM.length} value={CURRICULUM.filter(x=>done(x.id)).length} style={{width:'100%'}}/>
 <h3>Foundations and documentary track</h3><div style={{display:'grid',gap:8,marginBottom:16}}>{CURRICULUM.map((x,i)=><ClassicalButton key={x.id} aria-pressed={selected===x.id} onClick={()=>{setSelected(x.id);setShowRefs(false);}}>{i+1}. {x.title} · {done(x.id)?'Completed':x.requires.every(done)?'Ready':'Prerequisites'}</ClassicalButton>)}</div>
 <h3>{unit.title}</h3><p>{unit.track==='documentary'?'Qing documentary language: related to earlier literary grammar, but separated by time, genre and institutional usage. Both excerpts already appear elsewhere in this preview; this is application practice, not a guaranteed unseen transfer.':'Foundations: early Classical Chinese grammar through constructed practice, not historical source texts.'}</p>
 <ClassicalButton aria-expanded={showRefs} onClick={()=>setShowRefs(!showRefs)}>{showRefs?'Hide reading references':'Show reading references'}</ClassicalButton>
 {showRefs&&<div><p>Consult these checked lesson/section locators in your own copies. Page numbers refer to the printed edition, not the PDF viewer. Explanations and exercises here are original editorial material.</p>{unit.refs.map(r=><p key={r}>{r}</p>)}</div>}
 {missing.length>0?<p role="status">Complete first: {missing.map(id=>CURRICULUM.find(u=>u.id===id).title).join('; ')}.</p>:<>
 <p>{unit.prompt}</p><ClassicalChinese>{unit.text}</ClassicalChinese>
 <label>Curriculum first reading<textarea aria-label="Curriculum first reading" rows={4} style={classicalField} value={record.attempt} readOnly={record.submitted} onChange={e=>save({attempt:e.target.value})}/></label>
 {!record.submitted?<ClassicalButton disabled={!record.attempt.trim()} onClick={()=>save({submitted:true})}>Record curriculum reading</ClassicalButton>:<>
 <ClassicalButton aria-expanded={record.hint} onClick={()=>save({hint:!record.hint,hintSeen:true})}>{record.hint?'Hide curriculum hint':'Reveal curriculum hint'}</ClassicalButton>
 {record.hint&&<p>{unit.hint}</p>}
 {!record.feedback?<ClassicalButton onClick={()=>save({feedback:true})}>Reveal curriculum explanation</ClassicalButton>:<>
 <p>{unit.answer}</p>{unit.source&&<ClassicalSource passage={unit.source}/>}
 <h4>Apply the construction</h4><p>{unit.track==='documentary'?'Previously available historical excerpt.':'Second constructed sentence, withheld until the first explanation.'}</p><ClassicalChinese>{unit.transfer}</ClassicalChinese>
 <label>Curriculum second reading<textarea aria-label="Curriculum second reading" rows={3} style={classicalField} value={record.transfer} readOnly={record.transferSubmitted} onChange={e=>save({transfer:e.target.value})}/></label>
 {!record.transferSubmitted?<ClassicalButton disabled={!record.transfer.trim()} onClick={()=>save({transferSubmitted:true})}>Record second reading</ClassicalButton>:<>
 {!record.transferFeedback?<ClassicalButton onClick={()=>save({transferFeedback:true})}>Reveal second explanation</ClassicalButton>:<>
 <p>{unit.transferAnswer}</p>{unit.transferSource&&<ClassicalLibrarySource entry={unit.transferSource}/>}
 <label>Curriculum reflection<textarea aria-label="Curriculum reflection" rows={3} style={classicalField} value={record.reflection} readOnly={!!record.completedAt} onChange={e=>save({reflection:e.target.value})}/></label>
 {record.completedAt?<p role="status">Learning cycle recorded · {record.rating}. Completion does not establish mastery.</p>:<><p>Compare your second attempt with the explanation. Self-assess your understanding, including any outside help.</p><div style={{display:'flex',flexWrap:'wrap',gap:8}}>{['Needs more practice','Understood with help','Understood independently'].map(r=><ClassicalButton key={r} disabled={!record.reflection.trim()} onClick={()=>complete(r)}>{r}</ClassicalButton>)}</div><p style={{fontSize:14}}>Any recorded outcome unlocks the next lesson; revisit weak areas in Foundations and PAIN.</p></>}
 </>}
 </>}
 </>}
 </>}
 </>}
 <div style={{marginTop:16}}><ClassicalButton onClick={exportProgress}>Export curriculum progress (.txt)</ClassicalButton></div>
 </section>;
};


/* v0.5 adaptive study: locally scored, original multiple-choice micro-drills.
   A correct choice is evidence about an item, not a claim of reading mastery. */
const ADAPTIVE_SKILLS=[
 {id:'syntax',label:'Clause roles',unit:'clause'},
 {id:'predication',label:'Predication and negation',unit:'predication'},
 {id:'nominal',label:'Nominalization',unit:'nominal'},
 {id:'particles',label:'Particle functions',unit:'particles'},
 {id:'relations',label:'Clause relations',unit:'relations'},
 {id:'actors',label:'Omitted actors',unit:'relations'}
];
const ADAPTIVE_ITEMS=[
 {id:'syn1',skill:'syntax',level:1,text:'童取水',prompt:'Which expression is the object?',choices:['童','取','水'],correct:2,feedback:'水 is what the child takes; 童 is the actor and 取 the action.',errors:['subject/object reversal','predicate/object confusion','']},
 {id:'syn2',skill:'syntax',level:2,text:'使者告王其事',prompt:'Who is told about the matter?',choices:['使者','王','其事'],correct:1,feedback:'The messenger tells the king about the matter; 王 is the recipient.',errors:['speaker/recipient reversal','','recipient/content confusion']},
 {id:'pred1',skill:'predication',level:1,text:'此非善策',prompt:'What is negated?',choices:['A nominal classification','A past action','An imperative'],correct:0,feedback:'非 negates the assertion that this is a good plan.',errors:['','nominal/verbal confusion','negation/mood confusion']},
 {id:'pred2',skill:'predication',level:2,text:'民未食',prompt:'What is the force of 未 here?',choices:['The people are not food','The people have not yet eaten','The people must not eat'],correct:1,feedback:'未 negates 食 with a not-yet sense in this reading.',errors:['nominal/verbal confusion','','negation/mood confusion']},
 {id:'nom1',skill:'nominal',level:1,text:'耕田者',prompt:'What does 者 contribute here?',choices:['A person characterized by the action','An instrument for the action','A completed-action marker'],correct:0,feedback:'耕田者 denotes someone who cultivates fields.',errors:['','nominalizer/instrument confusion','nominalizer/aspect confusion']},
 {id:'nom2',skill:'nominal',level:2,text:'王之命',prompt:'Which expression is the head of the noun phrase?',choices:['王','之','命'],correct:2,feedback:'命 is the head; 王 modifies it. The phrase is the king’s command.',errors:['modifier/head reversal','particle/head confusion','']},
 {id:'part1',skill:'particles',level:1,text:'客見之',prompt:'What does 之 most naturally do here?',choices:['Links a modifier to a noun','Acts as the object of 見','Marks a question'],correct:1,feedback:'Here 之 is a pronominal object: the guest sees him, her or it.',errors:['pronoun/modifier confusion','','particle/mood confusion']},
 {id:'part2',skill:'particles',level:2,text:'以刀斷繩',prompt:'What is the role of 以刀?',choices:['States the reason','Names the actor','Introduces the instrument'],correct:2,feedback:'The knife is the means used to cut the rope.',errors:['cause/instrument confusion','instrument/actor confusion','']},
 {id:'part3',skill:'particles',level:2,text:'以病之故未至',prompt:'What is the function of 以…之故?',choices:['Gives the reason','Gives the instrument','Introduces reported speech'],correct:0,feedback:'Illness is the reason for not having arrived.',errors:['','cause/instrument confusion','cause/quotation confusion']},
 {id:'rel1',skill:'relations',level:1,text:'若水深則勿渡',prompt:'How are the two clauses related?',choices:['Concession','Condition and consequence','Two unrelated events'],correct:1,feedback:'若 introduces the condition and 則 its consequence: if the water is deep, do not cross.',errors:['condition/concession confusion','','clause relation missed']},
 {id:'rel2',skill:'relations',level:2,text:'雖遠必往',prompt:'What is the relation marked by 雖?',choices:['Instrument','Concession','Reported speech'],correct:1,feedback:'Although it is far, [someone] will certainly go.',errors:['clause relation missed','','clause relation missed']},
 {id:'act1',skill:'actors',level:1,text:'聞鐘即起',prompt:'What can we establish about the actor from this fragment?',choices:['It is explicitly the bell','It is explicitly a king','The actor must be inferred from context'],correct:2,feedback:'No person is named; the hearer and the person rising are naturally understood as the same absent further context.',errors:['invented explicit subject','invented explicit subject','']},
 {id:'act2',skill:'actors',level:2,text:'吏遣人取書',prompt:'Who is to fetch the document?',choices:['The person dispatched','Necessarily the clerk personally','The document itself'],correct:0,feedback:'吏 dispatches 人, who is the understood agent of 取.',errors:['','initiator/agent confusion','agent/object confusion']}
];
// Additional original contrast exercises. IDs remain stable across releases.
ADAPTIVE_ITEMS.push(
 {id:'syn3',skill:'syntax',level:1,text:'農耕田',prompt:'Which expression is the object?',choices:['農','耕','田'],correct:2,feedback:'田 is the field being cultivated; 農 is the actor.',errors:['subject/object reversal','predicate/object confusion',''],targets:['subject/object reversal','predicate/object confusion']},
 {id:'syn4',skill:'syntax',level:3,text:'王使臣問客其故',prompt:'Who is asked for the reason?',choices:['王','臣','客'],correct:2,feedback:'The king sends the official to ask the guest the reason; 客 is the recipient of 問.',errors:['speaker/recipient reversal','initiator/agent confusion',''],targets:['speaker/recipient reversal','recipient/content confusion']},
 {id:'pred3',skill:'predication',level:1,text:'此非玉',prompt:'What does 非 negate?',choices:['An action of polishing','The classification as jade','A command to find jade'],correct:1,feedback:'This is not jade; 非 negates a nominal classification.',errors:['nominal/verbal confusion','','negation/mood confusion'],targets:['nominal/verbal confusion']},
 {id:'pred4',skill:'predication',level:3,text:'勿言其事',prompt:'What is the force of 勿?',choices:['Do not speak of the matter','The matter is not speech','The matter has not yet been mentioned'],correct:0,feedback:'勿 introduces a negative injunction: do not speak of the matter.',errors:['','nominal/verbal confusion','negation/mood confusion'],targets:['negation/mood confusion']},
 {id:'nom3',skill:'nominal',level:1,text:'採藥者',prompt:'Who or what does this phrase denote?',choices:['The herbs','A person gathering herbs','A tool for gathering herbs'],correct:1,feedback:'者 makes the phrase refer to the performer of 採藥.',errors:['modifier/head reversal','','nominalizer/instrument confusion'],targets:['nominalizer/instrument confusion','nominalizer/aspect confusion']},
 {id:'nom4',skill:'nominal',level:3,text:'行路之人',prompt:'Which is the head of this expression?',choices:['行','路','人'],correct:2,feedback:'人 is the head, modified by 行路: a person travelling along a road.',errors:['modifier/head reversal','modifier/head reversal',''],targets:['modifier/head reversal','particle/head confusion']},
 {id:'part4',skill:'particles',level:1,text:'臣聞之',prompt:'What is the most natural function of 之?',choices:['Object pronoun','Marks possession before a noun','Introduces a cause'],correct:0,feedback:'之 is the object of 聞: I (your servant) heard it.',errors:['','pronoun/modifier confusion','particle/mood confusion'],targets:['pronoun/modifier confusion']},
 {id:'part5',skill:'particles',level:2,text:'以疾之故未行',prompt:'What does the first phrase express?',choices:['An implement used for travel','The cause of not travelling','The person giving an order'],correct:1,feedback:'Illness is the reason for the delay; this is a causal construction.',errors:['cause/instrument confusion','','cause/quotation confusion'],targets:['cause/instrument confusion','cause/quotation confusion']},
 {id:'part6',skill:'particles',level:3,text:'以繩繫之',prompt:'Distinguish the function of 以 and 之.',choices:['Cause and modifier','Subject and question','Instrument and object pronoun'],correct:2,feedback:'繩 is the means, and 之 is the object of 繫: tie it with a rope.',errors:['cause/instrument confusion','instrument/actor confusion',''],targets:['cause/instrument confusion','pronoun/modifier confusion','instrument/actor confusion']},
 {id:'rel3',skill:'relations',level:2,text:'雖飢不食',prompt:'Which relationship is expressed?',choices:['Although hungry, [someone] does not eat','If hungry, then [someone] does not eat','Because of food, [someone] is hungry'],correct:0,feedback:'雖 marks concession; the main clause holds despite the hunger.',errors:['','condition/concession confusion','clause relation missed'],targets:['condition/concession confusion']},
 {id:'rel4',skill:'relations',level:3,text:'若糧盡則歸雖未達亦歸',prompt:'How do the two pairs differ?',choices:['Both express instruments','First conditional, second concessive','First concessive, second conditional'],correct:1,feedback:'若…則 sets a condition; 雖…亦 presents a concession. The clauses can share an implicit actor.',errors:['clause relation missed','','condition/concession confusion'],targets:['condition/concession confusion','clause relation missed']},
 {id:'act3',skill:'actors',level:1,text:'見火即走',prompt:'Who runs away?',choices:['The fire','An unnamed person who sees the fire','A named official'],correct:1,feedback:'The perceiver is understood to run; the fragment names no person.',errors:['invented explicit subject','','invented explicit subject'],targets:['invented explicit subject']},
 {id:'act4',skill:'actors',level:3,text:'王命吏召醫治病者',prompt:'Who is expected to treat the sick person?',choices:['The king','The official who summons','The physician'],correct:2,feedback:'The king commands the official to summon the physician, whose role is to treat the patient.',errors:['initiator/agent confusion','initiator/agent confusion',''],targets:['initiator/agent confusion','agent/object confusion']}
);
const adaptiveEmpty=()=>({history:[],session:null,diagnosticDone:false,lastDaily:''});
const adaptiveState=data=>({...adaptiveEmpty(),...(data.adaptive||{})});
const adaptiveDay=()=>{const d=new Date();return [d.getFullYear(),String(d.getMonth()+1).padStart(2,'0'),String(d.getDate()).padStart(2,'0')].join('-');};
const adaptiveProfile=(data,skill)=>{
 const history=adaptiveState(data).history.filter(h=>h.skill===skill.id);
 const recent=history.slice(-5);
 const correct=recent.filter(h=>h.correct).length;
 const unit=curriculumRecords(data)[skill.unit];
 const historical=skill.id==='relations'||skill.id==='actors'||skill.id==='particles' ? CLASSICAL_LIBRARY.filter(p=>p.foundation===({relations:'conditional',actors:'ellipsis',particles:'reason'}[skill.id])).flatMap(p=>classicalRecord(data,p.id).history||[]) : [];
 const latestHistorical=historical.slice().sort((a,b)=>String(a.at).localeCompare(String(b.at))).pop();
 const errors={};history.filter(h=>!h.correct&&h.error).forEach(h=>errors[h.error]=(errors[h.error]||0)+1);
 const weak=unit?.rating==='Needs more practice'||(latestHistorical&&latestHistorical.rating!=='independent');
 const fresh=history.filter(h=>h.firstEncounter);
 return {history,recent,correct,weak,unitRating:unit?.rating||'',historicalRating:latestHistorical?.rating||'',freshCorrect:fresh.filter(h=>h.correct).length,freshCount:fresh.length,errors,
   status:!history.length?(weak?'Practice suggested':'Not assessed'):correct<recent.length?'Developing':history.length<3?'Limited evidence':'Recent items correct'};
};
const adaptiveQueue=(data,count,now=Date.now())=>{
 const state=adaptiveState(data);
 const ranked=ADAPTIVE_SKILLS.map(skill=>({skill,profile:adaptiveProfile(data,skill)})).sort((a,b)=>{
   const score=x=>(x.profile.weak?2:0)+(!x.profile.history.length?2:1-x.profile.correct/Math.max(1,x.profile.recent.length));
   return score(b)-score(a);
 });
 const candidates=ranked.flatMap(({skill,profile},rank)=>ADAPTIVE_ITEMS.filter(q=>q.skill===skill.id).map(q=>{
   const last=state.history.filter(h=>h.itemId===q.id).slice(-1)[0];
   const due=!!last&&last.dueAt<=now;
   const preferred=profile.freshCount>=2&&profile.freshCorrect===profile.freshCount&&profile.correct===profile.recent.length?3:profile.recent.length&&profile.correct===profile.recent.length?2:1;
   return {q,last,due,rank,score:(due?100:!last?80:-100)+ (last&&!last.correct?5:0) + (q.level===preferred?3:0)-rank*2};
 })).filter(x=>!x.last||x.due).sort((a,b)=>b.score-a.score||a.q.id.localeCompare(b.q.id));
 const out=[],used=new Set();
 for(const x of candidates)if(out.length<count&&!used.has(x.q.skill)){out.push(x.q.id);used.add(x.q.skill);}
 for(const x of candidates)if(out.length<count&&!out.includes(x.q.id))out.push(x.q.id);
 return out;
};
const adaptiveRemediation=(data,skillId,error)=>{
 const history=adaptiveState(data).history;
 return ADAPTIVE_ITEMS.filter(q=>q.skill===skillId).map(q=>{
   const last=history.filter(h=>h.itemId===q.id).slice(-1)[0];
   return {q,last,score:(q.targets?.includes(error)?40:0)+(!last?20:0)+(last&&!last.correct?5:0)-q.level};
 }).filter(x=>!x.last||!x.last.correct||x.q.targets?.includes(error)).sort((a,b)=>b.score-a.score||a.q.id.localeCompare(b.q.id)).slice(0,3).map(x=>x.q.id);
};
const HISTORICAL_DIFFICULTY=[
 {id:'lin-1839-trade',skill:'relations',level:1,reason:'Short conditional with explicit subject; recover the antecedent of 此.'},
 {id:'yongzheng-personal-responsibility',skill:'particles',level:2,reason:'Causal frame with deferential bureaucratic vocabulary and uncertain segmentation.'},
 {id:'maizhu-relief',skill:'actors',level:3,reason:'Longer chain of administrative actions; distinguish initiator, agents and recipients.'}
];
const adaptivePassages=(data,now=Date.now())=>HISTORICAL_DIFFICULTY.map(m=>{
 const passage=CLASSICAL_LIBRARY.find(p=>p.id===m.id);
 const profile=adaptiveProfile(data,ADAPTIVE_SKILLS.find(s=>s.id===m.skill));
 const r=classicalRecord(data,m.id);
 const history=r.history||[];
 const started=!!r.round?.attempt?.trim()||!!r.round?.submitted||history.length>0;
 const due=!!r.dueAt&&r.dueAt<=now;
 const ready=profile.freshCount>=2&&profile.freshCorrect===profile.freshCount&&profile.correct===profile.recent.length;
 const priority=due?100:r.dueAt? -100: started?60:30;
 return {...m,passage,started,due,scheduled:!!r.dueAt&&!due,ready,score:priority+(profile.weak?12:0)+(profile.recent.length>profile.correct?8:0)+(ready?m.level:4-m.level)};
}).sort((a,b)=>b.score-a.score||a.level-b.level);
const AdaptiveStudy=({data,persist,onNavigate})=>{
 const [tab,setTab]=useState('profile');
 const [size,setSize]=useState('4');
 const [choice,setChoice]=useState(null);
 const [confidence,setConfidence]=useState('unsure');
 const [notice,setNotice]=useState('');
 const state=adaptiveState(data);
 const session=state.session;
 const day=adaptiveDay();
 const running=session&&!session.completedAt;
 const item=running?ADAPTIVE_ITEMS.find(q=>q.id===session.ids[session.index]):null;
 const result=running?session.results[session.index]:null;
 const save=patch=>persist({adaptive:{...state,...patch}});
 const start=(kind,skillId='',error='')=>{
   if(running)return;
   if(kind==='diagnostic'&&state.diagnosticDone)return;
   if(kind==='daily'&&state.lastDaily===day)return;
   const ids=kind==='diagnostic'?ADAPTIVE_SKILLS.map(s=>ADAPTIVE_ITEMS.find(q=>q.skill===s.id).id):kind==='remediation'?adaptiveRemediation(data,skillId,error):adaptiveQueue(data,Number(size));
   if(!ids.length){setNotice('No new or due drills. Continue with curriculum or historical review.');return;}
   save({session:{kind,day,ids,index:0,results:[],completedAt:'',targetSkill:skillId,targetError:error}});setChoice(null);setConfidence('unsure');setNotice('');setTab('session');
 };
 const submit=()=>{
   if(!item||result||choice===null)return;
   const firstEncounter=!state.history.some(h=>h.itemId===item.id);
   const correct=choice===item.correct;
   const h={itemId:item.id,skill:item.skill,level:item.level,choice,correct,confidence,firstEncounter,error:item.errors[choice]||'',at:new Date().toISOString(),dueAt:Date.now()+(correct?(confidence==='sure'?7:3):1)*86400000};
   save({history:[...state.history,h],session:{...session,results:[...session.results,h]}});setChoice(null);
 };
 const next=()=>{
   if(!result)return;
   if(session.index+1===session.ids.length){save({session:{...session,completedAt:new Date().toISOString()},diagnosticDone:state.diagnosticDone||session.kind==='diagnostic',lastDaily:session.kind==='daily'?day:state.lastDaily});setTab('profile');setNotice('Study session completed.');}
   else save({session:{...session,index:session.index+1}});
   setChoice(null);setConfidence('unsure');
 };
 const historicalDue=CLASSICAL_LIBRARY.filter(p=>{const r=classicalRecord(data,p.id);return (classicalLibraryState(data)[p.id]||classicalNotebook(data)[p.foundation]||(p.foundation==='conditional'&&data.saved))&&(!r.dueAt||r.dueAt<=Date.now());}).length;
 const completed=CURRICULUM.filter(u=>curriculumRecords(data)[u.id]?.completedAt).length;
 const exportAdaptive=()=>classicalDownload(['ADAPTIVE STUDY RECORD','Multiple-choice evidence and self-assessments, not certified mastery.','',...ADAPTIVE_SKILLS.flatMap(s=>{const p=adaptiveProfile(data,s);return [s.label+' — '+p.status,'First encounters: '+p.freshCorrect+'/'+p.freshCount,'Curriculum self-assessment: '+p.unitRating,'Historical self-assessment: '+p.historicalRating,...Object.entries(p.errors).map(([e,n])=>e+': '+n),''];}),'DRILL HISTORY',...state.history.map(h=>[h.at,h.itemId,h.correct?'Correct':'Incorrect',h.firstEncounter?'First encounter':'Repeat',h.confidence,h.error,'Next: '+classicalDate(h.dueAt)].join(' | '))].join('\n'),'classical-adaptive-study.txt');
 return <section style={classicalCard}>
 <h2>Adaptive study</h2><p>Local, rule-based recommendations. Selected answers are scored against editorial keys; free-text readings remain self-assessed. First encounters and repeats are tracked separately.</p>
 <div style={{display:'flex',flexWrap:'wrap',gap:8,marginBottom:14}}>{[['profile','Competence profile'],['daily','Daily study'],['remediation','Targeted remediation'],['passages','Recommended passages'],['session','Active study session']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>{setTab(id);setNotice('');}}>{label}</ClassicalButton>)}</div>
 {tab==='profile'&&<>
 <h3>Grammar evidence profile</h3><p>{state.history.length} scored responses · {state.history.filter(h=>h.firstEncounter).length} distinct items</p>
 {ADAPTIVE_SKILLS.map(skill=>{const p=adaptiveProfile(data,skill);return <article key={skill.id} style={{borderTop:'1px solid #44403c',padding:'10px 0'}}><h4>{skill.label} · {p.status}</h4><p>Recent drills: {p.correct}/{p.recent.length} · First encounters: {p.freshCorrect}/{p.freshCount}</p>{p.unitRating&&<p>Curriculum self-assessment: {p.unitRating}</p>}{p.historicalRating&&<p>Historical review self-assessment: {p.historicalRating}</p>}{Object.entries(p.errors).map(([e,n])=><p key={e}>{n>=2?'Recurring error':'Recorded error'}: {e} ({n})</p>)}</article>;})}
 <ClassicalButton disabled={!!running||state.diagnosticDone} onClick={()=>start('diagnostic')}>{state.diagnosticDone?'Diagnostic completed':'Begin diagnostic'}</ClassicalButton>
 </>}
 {tab==='daily'&&<>
 <h3>Personal daily study</h3><p>Due items first, then new drills, prioritizing recorded difficulties. At most one daily drill session per local calendar day.</p>
 <label>Daily drill limit<select aria-label="Daily drill limit" style={classicalField} value={size} onChange={e=>setSize(e.target.value)}>{['3','4','6'].map(n=><option key={n} value={n}>{n} items</option>)}</select></label>
 <p>{adaptiveQueue(data,Number(size)).length} new or due drills available · {historicalDue} historical reviews due · {historicalVocabDue(data).length} vocabulary items due · {completed}/{CURRICULUM.length} curriculum cycles recorded</p>
 <ClassicalButton disabled={!!running||state.lastDaily===day||!adaptiveQueue(data,Number(size)).length} onClick={()=>start('daily')}>{state.lastDaily===day?'Daily session completed':'Start daily study'}</ClassicalButton>
 <div style={{display:'flex',flexWrap:'wrap',gap:8,marginTop:12}}><ClassicalButton onClick={()=>onNavigate('curriculum')}>Continue curriculum</ClassicalButton><ClassicalButton onClick={()=>onNavigate('schedule')}>Open scheduled historical reviews</ClassicalButton><ClassicalButton onClick={()=>onNavigate('vocabReview')}>Open vocabulary reviews</ClassicalButton></div>
 </>}
 {tab==='remediation'&&<>
 <h3>Targeted remediation</h3><p>Choose a recorded difficulty to practise related constructions. New examples are preferred; repeated items remain labelled as repeats. These optional sessions do not consume the daily study allowance.</p>
 {ADAPTIVE_SKILLS.map(skill=>{const p=adaptiveProfile(data,skill);return Object.entries(p.errors).map(([error,count])=><article key={skill.id+error} style={{borderTop:'1px solid #44403c',padding:'10px 0'}}><h4>{error}</h4><p>{skill.label} · {count} recorded error{count===1?'':'s'}</p><ClassicalButton disabled={!!running} onClick={()=>start('remediation',skill.id,error)}>Practise {error}</ClassicalButton></article>);})}
 {!state.history.some(h=>!h.correct&&h.error)&&<p>No selected-answer difficulties recorded yet. Complete the diagnostic first.</p>}
 </>}
 {tab==='passages'&&<>
 <h3>Recommended historical passages</h3><p>Ranked using due dates, recorded grammar difficulties and available evidence. Difficulty bands are editorial estimates, not standardized proficiency levels. These three existing library texts may already be familiar from other workspaces.</p>
 {adaptivePassages(data).map((p,i)=><article key={p.id} style={{borderTop:'1px solid #44403c',padding:'12px 0'}}><h4>{i+1}. {p.passage.title} · Level {p.level}</h4><p>{p.reason}</p><p>{p.due?'Review due':p.scheduled?'Scheduled for later':p.started?'Reading already started':'No library attempt recorded'} · {p.ready?'Strong recent drill evidence':'Limited or mixed drill evidence'}</p><ClassicalButton onClick={()=>onNavigate('library',p.id)}>Open recommended passage: {p.passage.title}</ClassicalButton></article>)}
 </>}
 {tab==='session'&&(!running?<p>No active session. Start a diagnostic or daily study.</p>:<>
 <h3>{session.kind==='diagnostic'?'Diagnostic placement':session.kind==='remediation'?'Targeted grammar remediation':'Daily grammar practice'} · {session.index+1}/{session.ids.length}</h3>
 <p>Constructed instructional sentence · difficulty {item.level} · {state.history.some(h=>h.itemId===item.id)&&!result||result&&!result.firstEncounter?'Repeat encounter':'First recorded encounter'}</p>
 <ClassicalChinese>{item.text}</ClassicalChinese><p>{item.prompt}</p>
 <fieldset style={{border:'1px solid #57534e',padding:12,minWidth:0}}><legend>Choose an interpretation</legend>{item.choices.map((c,i)=><label key={i} style={{display:'block',marginBottom:8}}><input type="radio" name="adaptive-answer" disabled={!!result} checked={(result?result.choice:choice)===i} onChange={()=>setChoice(i)}/> {c}</label>)}</fieldset>
 {!result?<><label>Confidence<select aria-label="Drill confidence" style={classicalField} value={confidence} onChange={e=>setConfidence(e.target.value)}><option value="unsure">Unsure</option><option value="sure">Confident</option></select></label><ClassicalButton disabled={choice===null} onClick={submit}>Check drill answer</ClassicalButton></>:<><p role="status">{result.correct?'Correct choice':'Incorrect choice'}</p><p>{item.feedback}</p>{result.error&&<p>Recorded difficulty: {result.error}</p>}<p>Next review: {classicalDate(result.dueAt)}</p><ClassicalButton onClick={next}>{session.index+1===session.ids.length?'Finish study session':'Next drill'}</ClassicalButton></>}
 </>)}
 {running&&tab!=='session'&&<p><ClassicalButton onClick={()=>setTab('session')}>Resume active study</ClassicalButton></p>}
 {notice&&<p role="status">{notice}</p>}
 <div style={{marginTop:16}}><ClassicalButton onClick={exportAdaptive}>Export adaptive study record (.txt)</ClassicalButton></div>
 </section>;
};


/* v0.6: additional attested readings with independent local study records.
   Source spelling is retained; punctuation, explanations and glosses are editorial. */
const EXTENDED_CORPUS=[
 {id:'analects-217',title:'Knowing and not knowing',period:'Pre-Qin',genre:'Philosophical dialogue',level:1,work:'論語/爲政第二',locator:'爲政 2.17; saying addressed to 由',url:'https://zh.wikisource.org/wiki/'+encodeURIComponent('論語/爲政第二'),
 text:'子曰由誨女知之乎知之爲知之不知爲不知是知也',punctuation:'子曰：「由，誨女知之乎！知之爲知之，不知爲不知，是知也。」',
 context:'A saying attributed to Confucius, addressing his disciple Zhong You. The received Analects is a layered compilation; the period label denotes its early textual tradition, not an exact date of composition.',
 grammar:'由 is the addressee. 女 is used for 汝. 之 is an object pronoun in 知之. The parallel 知 / 不知 clauses contrast knowledge with its absence; 是知也 identifies this attitude as knowledge.',
 translation:'The Master said: You, shall I teach you what knowing is? To acknowledge knowing what you know, and not knowing what you do not know: this is knowledge.',
 vocab:[['女','Second-person pronoun here; read as 汝.'],['爲','Treat or acknowledge as, in the parallel clauses.'],['是','This; points back to the preceding principle.']]},
 {id:'mencius-1a7',title:'Willingness and ability',period:'Pre-Qin',genre:'Political philosophy',level:2,work:'孟子/梁惠王上',locator:'梁惠王上 1A7, exchange beginning 不為者與不能者之形',url:'https://zh.wikisource.org/zh-hant/'+encodeURIComponent('孟子/梁惠王上'),
 text:'故王之不王非挾太山以超北海之類也王之不王是折枝之類也',punctuation:'故王之不王，非挾太山以超北海之類也；王之不王，是折枝之類也。',
 context:'Mengzi addresses King Xuan of Qi. The preceding comparison contrasts an impossible feat with a small service to an elder. The passage argues that the king’s failure to exercise benevolent rule is a question of action rather than capacity.',
 grammar:'王之不王 embeds a subject-predicate relation; the first 王 is the king and the second is verbal, exercising kingship. 非 negates the classification. 之類 means the category of such cases. 折枝 is a disputed expression; the translation uses the neutral idea of a small service rather than deciding its exact physical action.',
 translation:'Thus the king’s failure to rule as a true king is not of the kind that involves carrying Mount Tai and leaping over the Northern Sea. It is of the kind represented by performing a small service for an elder.',
 vocab:[['挾','Carry or hold under the arm.'],['之類','Of this type or category.'],['王','Noun in the first position, verbal in the second.']]},
 {id:'xunzi-learning',title:'Learning through accumulation',period:'Pre-Qin',genre:'Philosophical argument',level:2,work:'荀子/勸學篇',locator:'勸學, paragraph beginning 積土成山; main-text reading 致, with variant 至 in the online edition',url:'https://zh.wikisource.org/w/index.php?title='+encodeURIComponent('荀子/勸學篇')+'&oldid=2525786',
 text:'故不積蹞歩無以致千里不積小流無以成江海',punctuation:'故不積蹞歩，無以致千里；不積小流，無以成江海。',
 context:'The received Xunzi uses a series of analogies about accumulated effort. This excerpt retains the transcription’s 蹞歩 and 致; the source notes alternative 至. Interleaved commentary and variant labels are excluded from the main-text excerpt.',
 grammar:'故 introduces a conclusion. The paired 不積 clauses supply conditions by juxtaposition. 無以 plus verb means lacking the means to achieve a result. Parallelism links the two analogies.',
 translation:'Therefore, without accumulating small steps, there is no way to reach a thousand li; without accumulating small streams, there is no way to form rivers and seas.',
 vocab:[['蹞歩','A short or half step; variant spelling 跬步.'],['無以','No means by which to accomplish the following verb.'],['致','Reach or attain here; the source records 至 as a variant.']]},
 {id:'shiji-chen-she',title:'Ambition in a historical narrative',period:'Han',genre:'Historiography',level:2,work:'史記/卷048 陳涉世家',locator:'卷四十八, opening paragraph from 陳涉少時',url:'https://zh.wikisource.org/zh-hant/'+encodeURIComponent('史記/卷048'),
 text:'陳涉少時嘗與人傭耕輟耕之壟上悵恨久之曰苟富貴無相忘',punctuation:'陳涉少時，嘗與人傭耕。輟耕之壟上，悵恨久之，曰：「苟富貴，無相忘。」',
 context:'Sima Qian’s Han-period historical account of Chen She opens with an anecdote from his earlier life. The work narrates events before the Han; its composition period, rather than the setting of this anecdote, determines the corpus label.',
 grammar:'少時 and 嘗 establish time. The subject Chen She continues through 輟耕, 之壟上 and 曰. The first 之 after 耕 is verbal, go to; 久之 is a temporal expression. 苟 introduces a condition and 無 an injunction.',
 translation:'When Chen She was young, he once worked as a hired farm labourer with others. He stopped ploughing, went up onto a field ridge, and remained resentful for a long while. He said: If we become wealthy and honoured, let us not forget one another.',
 vocab:[['傭耕','Work as a hired agricultural labourer.'],['輟','Stop an activity.'],['苟','If; introducing a hypothetical condition.']]},
 {id:'lin-1839-extended',title:'Trade and imperial benevolence',period:'Qing',genre:'Diplomatic correspondence',level:3,work:CLASSICAL_LIBRARY[0].work,locator:'1839, paragraph containing 且如大黃茶葉湖絲等物',url:'https://zh.wikisource.org/zh/'+encodeURIComponent('林則徐致維多利亞女王照會'),
 text:'且如大黃茶葉湖絲等物皆國中寶貴之產貴國若不得此則無以為命而天朝一視同仁許其販運出洋絕不靳惜無非推恩外服以天地之心為心也',
 punctuation:'且如大黃茶葉湖絲等物，皆國中寶貴之產，貴國若不得此，則無以為命，而天朝一視同仁，許其販運出洋，絕不靳惜，無非推恩外服，以天地之心為心也。',
 context:'Lin Zexu’s communication to the British monarch presents Chinese exports as essential to Britain and permission to trade as imperial generosity. This is rhetorical argument, not independently established economic fact. The conditional clause overlaps with the earlier short library passage.',
 grammar:'且如 introduces examples. 若…則 and 無以 form the central conditional argument. 而 shifts to the Qing court, which remains the understood subject of 許 and 靳惜. 其 refers to the trading party in context. 以…為… frames taking the mind of Heaven and Earth as one’s own.',
 translation:'Take rhubarb, tea and Huzhou silk, for instance: all are valuable products of our country. If your country could not obtain them, it would have no means of sustaining itself. Yet the Celestial Court treats all with equal benevolence, allowing them to be traded overseas without withholding them, extending its favour beyond its borders and taking the mind of Heaven and Earth as its own.',
 vocab:[['湖絲','Silk associated with Huzhou.'],['靳惜','Be reluctant to give; withhold.'],['外服','Outlying or external domains in the imperial rhetorical vocabulary.'],['無以','Lack the means to do something.']]}
];

/* Extended administrative reading: contiguous transcription, with exact clause boundaries
   kept separately. The earlier short relief exercise is from the same memorial. */
const RELIEF_CLAUSES=[
 ['奏竊〈臣〉自長沙回署','The memorialist opens formally and reports returning from Changsha to his office.'],
 ['聞山東河南被水之民','聞 introduces what the official learned; 被水 describes the flood-affected people.'],
 ['因楚米價平有㩦挈眷口来至武昌漢口就食者','因 introduces the reason; the existential 有…者 refers to people coming with dependants in search of food.'],
 ['〈臣〉現行署布政司確查人口數目','臣 directs the acting provincial administration commissioner to ascertain the number of people. 署 marks an acting appointment here.'],
 ['每口日給米一升小口五合','Daily grain allowance: one sheng per person, five he for children. These are historical capacity units; five he is half a sheng.'],
 ['膳至来春和暖','Provide food until warmer weather next spring. The official apparatus is the implied agent.'],
 ['再行資給口糧盤費送回原籍復業','Then supply provisions and travel expenses and arrange return to their original registered places to resume their livelihoods.']
];
EXTENDED_CORPUS.push({
 id:'maizhu-1730-extended',title:'Famine relief and repatriation',period:'Qing',genre:'Administrative memorial',level:3,
 work:'硃批諭㫖 (四庫全書本)/卷213之4',locator:'邁柱, memorial of 雍正八年十一月二十九日, 同日又奏, opening passage through 復業. Transcription mirror checked 13 December 2026.',
 url:'https://wk.100ke.info/wiki/'+encodeURIComponent('硃批諭㫖_(四庫全書本)/卷213之4'),
 text:RELIEF_CLAUSES.map(c=>c[0]).join(''),
 punctuation:'奏竊〈臣〉自長沙回署，聞山東、河南被水之民，因楚米價平，有㩦挈眷口来至武昌、漢口就食者。〈臣〉現行署布政司確查人口數目，每口日給米一升，小口五合，膳至来春和暖，再行資給口糧盤費，送回原籍復業。',
 context:'The Huguang governor-general Maizhu describes refugees from Shandong and Henan seeking subsistence in Hubei. He reports a planned grain allowance and return assistance. This is the official’s report, not independent evidence that the relief was delivered. An earlier short exercise comes from later in the same memorial. The spelling and brackets follow the online transcription mirror.',
 grammar:'The passage shifts from the memorialist’s movements to the refugees’ movements, then to the official apparatus. 因 introduces a reason; 有…者 identifies a group; 行 introduces an administrative directive. The final clauses omit the agents of distribution and return arrangements.',
 translation:'I respectfully report that, after returning to my office from Changsha, I heard that among the flood-stricken people of Shandong and Henan, some had brought their families to Wuchang and Hankou seeking food because rice prices in Hubei were moderate. I am directing the acting provincial administration commissioner to ascertain their numbers accurately. Each person is to receive one sheng of rice per day, children five he, with food supplied until the warmer weather next spring. They are then to be provided with provisions and travelling expenses and sent back to their home places to resume their livelihoods.',
 vocab:[['就食','Go elsewhere to obtain food or subsistence.'],['署布政司','The acting provincial administration commissioner in this context.'],['小口','Children, or those classified as small mouths for relief rations.'],['盤費','Travel expenses.'],['復業','Resume one’s livelihood or occupation.']],
 clauses:RELIEF_CLAUSES
});
const VOCAB_REVIEW_RATINGS=[{id:'again',label:'Forgot',days:1},{id:'hard',label:'Recalled with difficulty',days:3},{id:'good',label:'Recalled independently',days:7}];
const historicalVocabCards=data=>EXTENDED_CORPUS.flatMap(p=>(corpusState(data)[p.id]?.vocab||[]).flatMap(term=>{
 const pair=p.vocab.find(v=>v[0]===term);return pair?[{id:p.id+':'+term,p,term,meaning:pair[1]}]:[];
}));
const historicalVocabRecords=data=>data.historicalVocabReviews&&typeof data.historicalVocabReviews==='object'&&!Array.isArray(data.historicalVocabReviews)?data.historicalVocabReviews:{};
const historicalVocabDue=(data,now=Date.now())=>historicalVocabCards(data).filter(c=>!historicalVocabRecords(data)[c.id]?.dueAt||historicalVocabRecords(data)[c.id].dueAt<=now);
const HistoricalVocabReview=({data,persist})=>{
 const [active,setActive]=useState(''),[attempt,setAttempt]=useState(''),[revealed,setRevealed]=useState(false);
 const cards=historicalVocabCards(data),records=historicalVocabRecords(data),due=historicalVocabDue(data);
 const card=due.find(c=>c.id===active);
 const choose=id=>{setActive(id);setAttempt('');setRevealed(false);};
 const grade=r=>{if(!card||!revealed||!attempt.trim())return;const now=Date.now(),next=now+r.days*86400000;const prior=records[card.id]?.history||[];persist({historicalVocabReviews:{...records,[card.id]:{dueAt:next,history:[...prior,{at:new Date(now).toISOString(),attempt:attempt.trim(),rating:r.id,dueAt:next}]}}});choose('');};
 const exportVocab=()=>classicalDownload(['HISTORICAL VOCABULARY REVIEW','Contextual meanings; learner self-assessment.','',...cards.flatMap(c=>[c.term,c.p.work+' · '+c.p.locator,c.p.url,c.meaning,'Next: '+classicalDate(records[c.id]?.dueAt),...(records[c.id]?.history||[]).map(h=>[h.at,h.rating,h.attempt].join(' | ')),''])].join('\n'),'historical-vocabulary-review.txt');
 return <section style={classicalCard}><h2>Historical vocabulary review</h2><p>Contextual vocabulary saved in Extended reading. Each source-specific meaning has its own review history, separate from Mandarin cards.</p><p role="status">{due.length} vocabulary items due · {cards.length-due.length} scheduled for later</p>
 {!cards.length&&<p>Save vocabulary from a historical reading to begin.</p>}
 {due.map(c=><ClassicalButton key={c.id} aria-pressed={active===c.id} onClick={()=>choose(c.id)}>{c.term} · {c.p.title}</ClassicalButton>)}
 {card&&<div style={{marginTop:14}}><ClassicalChinese>{card.term}</ClassicalChinese><p>{card.p.work} · {card.p.title}</p><label>Vocabulary recall attempt<textarea aria-label="Vocabulary recall attempt" style={classicalField} rows={3} value={attempt} readOnly={revealed} onChange={e=>setAttempt(e.target.value)}/></label>
 {!revealed?<ClassicalButton disabled={!attempt.trim()} onClick={()=>setRevealed(true)}>Reveal vocabulary meaning</ClassicalButton>:<><p>{card.meaning}</p><div style={{display:'flex',gap:8,flexWrap:'wrap'}}>{VOCAB_REVIEW_RATINGS.map(r=><ClassicalButton key={r.id} onClick={()=>grade(r)}>{r.label} · {r.days}d</ClassicalButton>)}</div></>}
 </div>}
 {cards.length>0&&<><h3>Review catalogue</h3>{cards.map(c=><details key={c.id}><summary>{c.term} · {c.p.title} · {records[c.id]?.dueAt?classicalDate(records[c.id].dueAt):'New'}</summary>{(records[c.id]?.history||[]).map((h,i)=><p key={i}>{classicalDate(h.at)} · {h.rating}: {h.attempt}</p>)}</details>)}<ClassicalButton onClick={exportVocab}>Export historical vocabulary reviews (.txt)</ClassicalButton></>}
 </section>;
};
const ClauseReading=({entry,record,update})=>{
 const [index,setIndex]=useState(0);
 const clauses=entry.clauses||[];
 const item=clauses[index];
 const notes=record.clauseNotes||{};
 const note=notes[index]||{attempt:'',revealed:false};
 const save=patch=>update({clauseNotes:{...notes,[index]:{...note,...patch}}});
 if(!item)return null;
 return <section style={{borderTop:'1px solid #57534e',marginTop:16,paddingTop:10}}><h3>Clause-by-clause reading</h3><p>Editorial segments retain every source character. Try the segment before revealing the analysis.</p>
 <p role="status">{Object.values(notes).filter(x=>x.revealed).length} of {clauses.length} clauses reviewed</p>
 <div style={{display:'flex',gap:6,flexWrap:'wrap'}}>{clauses.map((c,i)=><ClassicalButton key={i} aria-pressed={i===index} onClick={()=>setIndex(i)}>Clause {i+1}</ClassicalButton>)}</div>
 <ClassicalChinese>{item[0]}</ClassicalChinese><label>Clause interpretation<textarea aria-label="Clause interpretation" style={classicalField} rows={3} value={note.attempt} readOnly={note.revealed} onChange={e=>save({attempt:e.target.value})}/></label>
 {!note.revealed?<ClassicalButton disabled={!note.attempt.trim()} onClick={()=>save({revealed:true})}>Reveal clause analysis</ClassicalButton>:<p>{item[1]}</p>}</section>;
};
const corpusState=data=>data.extendedCorpus&&typeof data.extendedCorpus==='object'&&!Array.isArray(data.extendedCorpus)?data.extendedCorpus:{};
const corpusFresh=()=>({attempt:'',submitted:false,hints:[],seen:[],assisted:false,familiar:false,revision:'',rating:'',vocab:[],clauseNotes:{}});
const ExtendedReading=({data,persist,initialSelected=''})=>{
 const [period,setPeriod]=useState('All periods'),[genre,setGenre]=useState('All genres'),[selected,setSelected]=useState(initialSelected),[tab,setTab]=useState('read');
 const store=corpusState(data),p=EXTENDED_CORPUS.find(x=>x.id===selected),r={...corpusFresh(),...(store[selected]||{})};
 const entries=EXTENDED_CORPUS.filter(x=>(period==='All periods'||period===x.period)&&(genre==='All genres'||genre===x.genre));
 const update=patch=>persist({extendedCorpus:{...store,[selected]:{...r,...patch}}});
 const vocab=EXTENDED_CORPUS.flatMap(x=>(store[x.id]?.vocab||[]).map(term=>({p:x,term,meaning:x.vocab.find(v=>v[0]===term)?.[1]||''})));
 const [revealed,setRevealed]=useState({});
 const exportCorpus=()=>classicalDownload(['EXTENDED HISTORICAL READING','Online transcriptions, not manuscript collation. Assessments are self-reported.','',...EXTENDED_CORPUS.filter(x=>store[x.id]).flatMap(x=>{const a=store[x.id];return [x.title,x.period+' | '+x.genre,x.work,x.locator,x.url,x.text,'First reading: '+a.attempt,'Previously familiar: '+(a.familiar?'Yes':'Not reported'),'Prior exposure: '+(a.priorExposure||'Not recorded in earlier version'),'Assistance: '+(a.assisted?'Yes':'Not reported'),'Annotations revealed: '+a.seen.join(', '),'Revised reading: '+a.revision,'Self-assessment: '+a.rating,'Saved vocabulary: '+a.vocab.join(', '),...Object.entries(a.clauseNotes||{}).map(([i,n])=>'Clause '+(Number(i)+1)+': '+n.attempt+' | Analysis revealed: '+(n.revealed?'Yes':'No')),''];})].join('\n'),'extended-historical-reading.txt');
 return <section style={classicalCard}><h2>Extended historical reading</h2><p>Read across early philosophical texts, Han historiography and later imperial documents. Period describes the received textual tradition or composition, not necessarily the events described. Levels are editorial estimates.</p>
 <div style={{display:'flex',gap:8,flexWrap:'wrap',marginBottom:12}}>{[['read','Corpus reader'],['vocab','Historical vocabulary'],['compare','Cross-period comparison']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>setTab(id)}>{label}</ClassicalButton>)}</div>
 {tab==='read'&&<>
 <label>Historical period<select aria-label="Historical period" style={classicalField} value={period} onChange={e=>{setPeriod(e.target.value);setSelected('');}}>{['All periods','Pre-Qin','Han','Qing'].map(x=><option key={x}>{x}</option>)}</select></label>
 <label>Historical genre<select aria-label="Historical genre" style={classicalField} value={genre} onChange={e=>{setGenre(e.target.value);setSelected('');}}>{['All genres',...new Set(EXTENDED_CORPUS.map(x=>x.genre))].map(x=><option key={x}>{x}</option>)}</select></label>
 <p role="status">{entries.length} matching readings</p>
 <div style={{display:'grid',gap:8}}>{entries.map(x=><ClassicalButton key={x.id} aria-pressed={selected===x.id} onClick={()=>setSelected(x.id)}>{x.title} · Level {x.level}{store[x.id]?.rating?' · Assessed':''}</ClassicalButton>)}</div>
 {p&&<><h3>{p.title}</h3><p>{p.period} · {p.genre}</p><p>{p.context}</p><ClassicalLibrarySource entry={p}/><p>Source links and context may assist your interpretation. No novelty is guaranteed; mark earlier familiarity below.</p>
 <ClassicalChinese>{p.text}</ClassicalChinese>
 <OfflineStudyControl kind="corpus" id={p.id}/>
 <ReadingExposureNotice value={r.priorExposure||previousExposure(data,p.id)}/>
 <label><input type="checkbox" disabled={r.submitted} checked={r.familiar} onChange={e=>update({familiar:e.target.checked})}/> I have encountered this text before.</label>
 <label>Independent reading attempt<textarea aria-label="Independent reading attempt" style={classicalField} rows={5} readOnly={r.submitted} value={r.attempt} onChange={e=>update({attempt:e.target.value})}/></label>
 {!r.submitted?<ClassicalButton disabled={!r.attempt.trim()} onClick={()=>update({submitted:true,priorExposure:previousExposure(data,p.id)})}>Record extended reading</ClassicalButton>:<>
 {[['Punctuation',p.punctuation],['Grammatical analysis',p.grammar],['Translation',p.translation]].map(([label,content],i)=><div key={label} style={{marginTop:10}}><ClassicalButton aria-expanded={r.hints.includes(i)} onClick={()=>update({hints:r.hints.includes(i)?r.hints.filter(n=>n!==i):[...r.hints,i],seen:[...new Set([...r.seen,i])]})}>{r.hints.includes(i)?'Hide ':'Reveal '}{label}</ClassicalButton>{r.hints.includes(i)&&<p>{content}</p>}</div>)}
 {p.clauses&&<ClauseReading key={p.id} entry={p} record={r} update={update}/>}
 <h4>Contextual vocabulary</h4>{p.vocab.map(([term,meaning])=><div key={term}><p><strong lang="zh-Hant">{term}</strong> — {meaning}</p><ClassicalButton disabled={r.vocab.includes(term)} onClick={()=>update({vocab:[...r.vocab,term]})}>{r.vocab.includes(term)?'Saved: ':'Save vocabulary: '}{term}</ClassicalButton></div>)}
 <label>Revised extended reading<textarea aria-label="Revised extended reading" rows={4} style={classicalField} readOnly={!!r.rating} value={r.revision} onChange={e=>update({revision:e.target.value})}/></label>
 {!r.rating?<><label><input type="checkbox" checked={r.assisted} onChange={e=>update({assisted:e.target.checked})}/> I needed outside help or the annotations to understand the text.</label><p>Assess your first reading after comparing the translation. This is not an automated grade.</p><div style={{display:'flex',gap:8,flexWrap:'wrap'}}>{CLASSICAL_RATINGS.map(x=><ClassicalButton key={x.id} disabled={!r.seen.includes(2)||!r.revision.trim()||(x.id==='independent'&&r.assisted)} onClick={()=>update({rating:x.id,assessedAt:new Date().toISOString()})}>{x.label}</ClassicalButton>)}</div></>:<p role="status">Reading assessment saved: {CLASSICAL_RATINGS.find(x=>x.id===r.rating)?.label}.</p>}
 </>}</>}
 </>}
 {tab==='vocab'&&<><h3>Historical vocabulary notebook</h3><p>Saved terms retain their source-specific sense. Reveal the gloss after recalling it; this is manual practice. Scheduled reviews are available in PAIN → Historical vocabulary review.</p>{!vocab.length&&<p>No terms saved yet.</p>}{vocab.map(x=>{const id=x.p.id+':'+x.term;return <article key={id} style={{borderTop:'1px solid #44403c',padding:'10px 0'}}><ClassicalChinese>{x.term}</ClassicalChinese><p>{x.p.work} · {x.p.title}</p><ClassicalButton onClick={()=>setRevealed({...revealed,[id]:!revealed[id]})}>{revealed[id]?'Hide gloss':'Recall gloss'}: {x.term}</ClassicalButton>{revealed[id]&&<p>{x.meaning}</p>}</article>;})}</>}
 {tab==='compare'&&<><h3>Cross-period comparison: 無以</h3><p>These are excerpts from readings above. Opening the comparison may make their wording familiar.</p><ClassicalChinese>無以致千里</ClassicalChinese><p>荀子 · a philosophical analogy about cumulative effort.</p><ClassicalChinese>則無以為命</ClassicalChinese><p>林則徐 · a diplomatic argument about dependence on trade.</p><p>Both employ 無以 followed by a verbal expression to indicate a lack of means. Similarity of construction does not imply identical historical meanings or rhetorical purposes.</p><p><a href={EXTENDED_CORPUS[2].url} target="_blank" rel="noreferrer">Xunzi source</a> · <a href={EXTENDED_CORPUS[4].url} target="_blank" rel="noreferrer">Lin Zexu source</a></p><h3>Cross-period comparison: embedded actors</h3><ClassicalChinese>王之不王</ClassicalChinese><p>孟子: a ruler is both the referent of the first 王 and the understood agent of the second, verbal 王.</p><ClassicalChinese>〈臣〉現行署布政司確查人口數目</ClassicalChinese><p>邁柱: the memorialist initiates an order; the acting commissioner is to ascertain the numbers. Identifying the grammatical actor requires identifying the administrative relationship, not just locating the first noun.</p><p><a href={EXTENDED_CORPUS[1].url} target="_blank" rel="noreferrer">Mengzi source</a> · <a href={EXTENDED_CORPUS[5].url} target="_blank" rel="noreferrer">Maizhu source</a></p></>}
 <div style={{marginTop:16}}><ClassicalButton onClick={exportCorpus}>Export extended reading record (.txt)</ClassicalButton></div></section>;
};


/* v0.7: manually aligned research apparatus. All imported witnesses are
   learner-supplied; equality of readings does not establish independent witnesses. */
const researchState=data=>data.researchApparatus&&typeof data.researchApparatus==='object'&&!Array.isArray(data.researchApparatus)?data.researchApparatus:{};
const researchEmpty=()=>({witnesses:[],alignments:[]});
const witnessDraft=()=>({title:'',locator:'',url:'',text:''});
const alignmentDraft=()=>({base:'',witnessId:'',variant:'',translation:'',note:'',kind:'Translation note'});
const uniqueOffset=(text,quote)=>{if(!quote.trim())return -1;const i=text.indexOf(quote);return i>=0&&text.indexOf(quote,i+1)===-1?i:-1;};
const researchCitation=p=>[p.work,p.locator,p.url].filter(Boolean).join(' · ');
const ResearchApparatus=({data,persist})=>{
 const [selected,setSelected]=useState(EXTENDED_CORPUS[0].id),[tab,setTab]=useState('witnesses');
 const [wDraft,setWDraft]=useState(witnessDraft),[draft,setDraft]=useState(alignmentDraft),[editing,setEditing]=useState(''),[query,setQuery]=useState(''),[status,setStatus]=useState('');
 const all=researchState(data),entry=EXTENDED_CORPUS.find(x=>x.id===selected),record={...researchEmpty(),...all[selected]};
 const witness=record.witnesses.find(w=>w.id===draft.witnessId);
 const baseStart=uniqueOffset(entry.text,draft.base),variantStart=witness?uniqueOffset(witness.text,draft.variant):-1;
 const valid=baseStart>=0&&!!(draft.translation.trim()||draft.note.trim())&&(!draft.witnessId||!!witness&&variantStart>=0);
 const save=patch=>persist({researchApparatus:{...all,[selected]:{...record,...patch}}});
 const resetAlignment=()=>{setDraft(alignmentDraft());setEditing('');};
 const switchDoc=id=>{setSelected(id);setWDraft(witnessDraft());resetAlignment();setStatus('');};
 const addWitness=e=>{e.preventDefault();if(!wDraft.title.trim()||!wDraft.locator.trim()||!wDraft.text.trim()||(wDraft.url.trim()&&!philoSafeURL(wDraft.url.trim())))return;
 const w={...wDraft,id:dossierNewId(),title:wDraft.title.trim(),locator:wDraft.locator.trim(),url:wDraft.url.trim(),addedAt:new Date().toISOString()};
 save({witnesses:[...record.witnesses,w]});setWDraft(witnessDraft());setStatus('Witness saved without modifying the base transcription.');};
 const addAlignment=e=>{e.preventDefault();if(!valid)return;
 const prev=record.alignments.find(a=>a.id===editing);
 const a={...draft,id:prev?.id||dossierNewId(),baseStart,baseEnd:baseStart+draft.base.length,variantStart:witness?variantStart:null,variantEnd:witness?variantStart+draft.variant.length:null,createdAt:prev?.createdAt||new Date().toISOString(),updatedAt:new Date().toISOString()};
 save({alignments:prev?record.alignments.map(x=>x.id===a.id?a:x):[...record.alignments,a]});resetAlignment();setStatus('Aligned translation or annotation saved.');};
 const indexed=EXTENDED_CORPUS.flatMap(p=>(all[p.id]?.alignments||[]).map(a=>({p,a,w:all[p.id]?.witnesses?.find(w=>w.id===a.witnessId)}))).filter(({p,a,w})=>[p.title,p.work,a.base,a.translation,a.note,a.kind,a.variant,w?.title].join(' ').toLowerCase().includes(query.trim().toLowerCase()));
 const exportResearch=()=>{const lines=['RESEARCH APPARATUS — '+entry.title,'BASE SOURCE: '+researchCitation(entry),'BASE TRANSCRIPTION (unchanged)',entry.text,'','WITNESSES — learner-supplied, not independently collated'];
 record.witnesses.forEach(w=>lines.push(w.id+' | '+w.title,w.locator,w.url,w.text,''));
 lines.push('ALIGNED TRANSLATIONS AND ANNOTATIONS — learner-authored');
 record.alignments.slice().sort((a,b)=>a.baseStart-b.baseStart).forEach(a=>{const w=record.witnesses.find(w=>w.id===a.witnessId);lines.push(a.kind+' | Base UTF-16 offsets '+a.baseStart+'–'+a.baseEnd,a.base,'Citation: '+researchCitation(entry));if(w)lines.push('Witness: '+w.title+' · '+w.locator+' · '+w.url,'Witness UTF-16 offsets '+a.variantStart+'–'+a.variantEnd,a.variant);lines.push('Translation: '+a.translation,'Annotation: '+a.note,'');});
 classicalDownload(lines.join('\n'),'classical-research-apparatus.txt');};
 return <section style={classicalCard}><h2>Advanced research desk</h2><p>Compare transcriptions and editions without replacing the base text. Imported readings are not authenticated witnesses; alignment is manual and does not establish a textual genealogy.</p>
 <label>Research document<select aria-label="Research document" style={classicalField} value={selected} onChange={e=>switchDoc(e.target.value)}>{EXTENDED_CORPUS.map(p=><option key={p.id} value={p.id}>{p.title}</option>)}</select></label>
 <div style={{display:'flex',gap:8,flexWrap:'wrap',marginBottom:12}}>{[['witnesses','Textual witnesses'],['alignment','Parallel translation editor'],['index','Research annotation index']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>{setTab(id);setStatus('');}}>{label}</ClassicalButton>)}</div>
 {tab==='witnesses'&&<><h3>Base transcription and witnesses</h3><div style={{display:'grid',gridTemplateColumns:'repeat(auto-fit,minmax(min(100%,280px),1fr))',gap:10}}>
 <article style={classicalCard}><h4>Base transcription</h4><ClassicalLibrarySource entry={entry}/><ClassicalChinese>{entry.text}</ClassicalChinese></article>
 {record.witnesses.map(w=><article key={w.id} style={classicalCard}><h4>{w.title}</h4><p>{w.locator}</p>{philoSafeURL(w.url)&&<a href={philoSafeURL(w.url)} target="_blank" rel="noreferrer">Open witness source</a>}<p>Unverified learner-supplied transcription</p><ClassicalChinese>{w.text}</ClassicalChinese><ClassicalButton disabled={record.alignments.some(a=>a.witnessId===w.id)} onClick={()=>save({witnesses:record.witnesses.filter(x=>x.id!==w.id)})}>Remove witness</ClassicalButton></article>)}</div>
 <h3>Import another witness</h3><form onSubmit={addWitness}>{[['title','Witness edition title'],['locator','Witness locator'],['url','Witness URL'],['text','Witness transcription']].map(([k,label])=><label key={k}>{label}{k==='text'?<textarea required aria-label={label} style={classicalField} rows={5} value={wDraft[k]} onChange={e=>setWDraft({...wDraft,[k]:e.target.value})}/>:<input required={k!=='url'} aria-label={label} style={classicalField} value={wDraft[k]} onChange={e=>setWDraft({...wDraft,[k]:e.target.value})}/>}</label>)}<button type="submit" disabled={!!wDraft.url.trim()&&!philoSafeURL(wDraft.url.trim())} style={classicalBtn}>Save textual witness</button></form></>}
 {tab==='alignment'&&<><h3>Aligned translation and annotation</h3><p>Copy a unique contiguous quotation from the unchanged base. If comparing another witness, copy its exact corresponding text too. Offsets refer to JavaScript UTF-16 indices, not printed character numbering.</p><ClassicalChinese>{entry.text}</ClassicalChinese>
 <form onSubmit={addAlignment}><label>Base quotation<textarea required aria-label="Base quotation" style={classicalField} rows={3} value={draft.base} onChange={e=>setDraft({...draft,base:e.target.value})}/></label>
 {draft.base&&baseStart<0&&<p role="alert">Base quotation must occur exactly once in the source.</p>}
 <label>Compare witness<select aria-label="Compare witness" style={classicalField} value={draft.witnessId} onChange={e=>setDraft({...draft,witnessId:e.target.value,variant:''})}><option value="">Base only</option>{record.witnesses.map(w=><option key={w.id} value={w.id}>{w.title}</option>)}</select></label>
 {witness&&<><ClassicalChinese>{witness.text}</ClassicalChinese><label>Witness quotation<textarea required aria-label="Witness quotation" style={classicalField} rows={3} value={draft.variant} onChange={e=>setDraft({...draft,variant:e.target.value})}/></label>{draft.variant&&variantStart<0&&<p role="alert">Witness quotation must occur exactly once in the witness.</p>}</>}
 <label>Annotation category<select aria-label="Annotation category" style={classicalField} value={draft.kind} onChange={e=>setDraft({...draft,kind:e.target.value})}>{['Translation note','Textual variant','Grammatical observation','Historical observation','Unresolved question'].map(t=><option key={t}>{t}</option>)}</select></label>
 <label>Aligned translation<textarea aria-label="Aligned translation" style={classicalField} rows={4} value={draft.translation} onChange={e=>setDraft({...draft,translation:e.target.value})}/></label>
 <label>Research annotation<textarea aria-label="Research annotation" style={classicalField} rows={3} value={draft.note} onChange={e=>setDraft({...draft,note:e.target.value})}/></label>
 <button type="submit" style={classicalBtn} disabled={!valid}>{editing?'Update aligned annotation':'Save aligned annotation'}</button>{editing&&<ClassicalButton onClick={resetAlignment}>Cancel annotation edit</ClassicalButton>}</form>
 {record.alignments.map(a=><article key={a.id} style={{...classicalCard,marginTop:10}}><h4>{a.kind}</h4><div style={{display:'grid',gridTemplateColumns:'repeat(auto-fit,minmax(min(100%,220px),1fr))',gap:10}}><div><strong>Base quotation</strong><ClassicalChinese>{a.base}</ClassicalChinese></div>{a.witnessId&&<div><strong>{record.witnesses.find(w=>w.id===a.witnessId)?.title}</strong><ClassicalChinese>{a.variant}</ClassicalChinese></div>}<div><strong>Personal translation</strong><p>{a.translation}</p></div></div><p>{a.note}</p><p style={{fontSize:13}}>{researchCitation(entry)}</p><div style={{display:'flex',gap:8,flexWrap:'wrap'}}><ClassicalButton onClick={()=>{setEditing(a.id);setDraft({base:a.base,witnessId:a.witnessId,variant:a.variant,translation:a.translation,note:a.note,kind:a.kind});}}>Edit aligned annotation</ClassicalButton><ClassicalButton onClick={()=>{save({alignments:record.alignments.filter(x=>x.id!==a.id)});if(editing===a.id)resetAlignment();}}>Remove aligned annotation</ClassicalButton></div></article>)}</>}
 {tab==='index'&&<><h3>Search research annotations</h3><label>Search annotations<input aria-label="Search annotations" style={classicalField} value={query} onChange={e=>setQuery(e.target.value)}/></label><p role="status">{indexed.length} matching annotations</p>{indexed.map(({p,a,w})=><article key={p.id+a.id} style={{borderTop:'1px solid #44403c',padding:'10px 0'}}><h4>{p.title} · {a.kind}</h4><ClassicalChinese>{a.base}</ClassicalChinese><p>{a.translation}</p><p>{a.note}</p>{w&&<p>Witness: {w.title} · {a.variant}</p>}<p>{researchCitation(p)}</p><ClassicalButton onClick={()=>{switchDoc(p.id);setTab('alignment');}}>Open annotated document</ClassicalButton></article>)}</>}
 {status&&<p role="status">{status}</p>}
 <div style={{marginTop:16}}><ClassicalButton onClick={exportResearch}>Export research apparatus (.txt)</ClassicalButton></div>
 </section>;
};


/* v0.7.1: a source-linked reference index, not automated entity recognition.
   Nominal Qing era years are not converted into exact Gregorian dates. */
const QING_ERAS=[
 ['順治','Shunzhi',1644,1661],['康熙','Kangxi',1662,1722],['雍正','Yongzheng',1723,1735],['乾隆','Qianlong',1736,1795],['嘉慶','Jiaqing',1796,1820],['道光','Daoguang',1821,1850],['咸豐','Xianfeng',1851,1861],['同治','Tongzhi',1862,1874],['光緒','Guangxu',1875,1908],['宣統','Xuantong',1909,1911]
];
const ERA_REFERENCE='https://academic.oup.com/california-scholarship-online/book/14992/chapter-abstract/169363713';
const ERA_METHOD='https://academic.oup.com/princeton-scholarship-online/book/58435/chapter-abstract/484779346';
const OFFICE_REFERENCE='https://ctext.org/wiki.pl?chapter=145958&if=en';
const HIST_REF=[
 {term:'由',type:'Person',doc:'analects-217',meaning:'Zhong You (仲由), a disciple addressed in the saying.',scope:'Identification from the dialogue and received Analects tradition.'},
 {term:'王',type:'Title',doc:'mencius-1a7',meaning:'The ruler addressed as king, conventionally identified as King Xuan of Qi.',scope:'In 王之不王 the second 王 is verbal, not another title.'},
 {term:'陳涉',type:'Person',doc:'shiji-chen-she',meaning:'Chen She (Chen Sheng), the subject of this historical biography.',scope:'The Han composition describes earlier events.'},
 {term:'天朝',type:'Institutional language',doc:'lin-1839-extended',meaning:'The Qing court’s self-designation in this diplomatic argument.',scope:'Rhetorical self-description, not a neutral name for all Chinese institutions.'},
 {term:'外服',type:'Institutional language',doc:'lin-1839-extended',meaning:'External or outlying domains in the imperial rhetorical vocabulary.',scope:'Contextual interpretation; does not establish legal jurisdiction over Britain.'},
 {term:'署布政司',type:'Office',doc:'maizhu-1730-extended',meaning:'Acting provincial administration commissioner in this directive.',scope:'The provincial administration commission handled provincial fiscal and administrative business. 署 signals acting status; the phrase is not a personal name.',ref:OFFICE_REFERENCE,refLabel:'皇朝通典, 卷34, 布政使司'},
 {term:'武昌',type:'Place',doc:'maizhu-1730-extended',meaning:'Wuchang, a destination for the refugees named in the memorial.',scope:'Historical place-name; do not substitute a modern administrative boundary.'},
 {term:'漢口',type:'Place',doc:'maizhu-1730-extended',meaning:'Hankou, another named destination for refugees.',scope:'Historical place-name in the Huguang context.'},
 {term:'原籍',type:'Institutional language',doc:'maizhu-1730-extended',meaning:'Original registered home locality to which the refugees were to be returned.',scope:'The text reports a planned measure, not proof of its implementation.'}
];
const HIST_CHRONOLOGY=[
 {doc:'maizhu-1730-extended',year:1730,original:'雍正八年十一月二十九日',basis:'Memorial date in the source heading; lunar month and day retained.'},
 {doc:'lin-1839-extended',year:1839,original:'1839 (道光十九年 nominal correspondence)',basis:'Year attributed to the communication; no exact day conversion asserted.'}
];
const termIndexState=data=>data.historicalReference&&typeof data.historicalReference==='object'&&!Array.isArray(data.historicalReference)?data.historicalReference:{terms:[]};
const termOccurrences=(text,term)=>{if(!term)return [];const out=[];let start=0;while(start<text.length){const i=text.indexOf(term,start);if(i<0)break;out.push(i);start=i+term.length;}return out;};
const HistoricalReferenceDesk=({data,persist})=>{
 const [tab,setTab]=useState('index'),[doc,setDoc]=useState('maizhu-1730-extended'),[filter,setFilter]=useState('All categories'),[query,setQuery]=useState(''),[era,setEra]=useState('雍正'),[year,setYear]=useState('8'),[term,setTerm]=useState(''),[meaning,setMeaning]=useState(''),[category,setCategory]=useState('Personal term'),[status,setStatus]=useState('');
 const store=termIndexState(data),custom=Array.isArray(store.terms)?store.terms:[],entry=EXTENDED_CORPUS.find(p=>p.id===doc),eraEntry=QING_ERAS.find(e=>e[0]===era);
 const n=Number(year),validYear=year.trim()!==''&&Number.isInteger(n)&&n>=1&&n<=eraEntry[3]-eraEntry[2]+1;
 const curated=HIST_REF.map(x=>({...x,origin:'Editorial reference'}));
 const entries=[...curated,...custom.map(x=>({...x,origin:'Learner annotation'}))];
 const matches=entries.filter(x=>(filter==='All categories'||x.type===filter)&&[x.term,x.meaning,x.scope,x.type,EXTENDED_CORPUS.find(p=>p.id===x.doc)?.title].join(' ').toLowerCase().includes(query.trim().toLowerCase()));
 const hits=entries.filter(x=>x.doc===doc).map(x=>({...x,offsets:termOccurrences(entry.text,x.term)})).filter(x=>x.offsets.length);
 const add=e=>{e.preventDefault();if(!term.trim()||!meaning.trim()||!termOccurrences(entry.text,term).length)return;const item={id:dossierNewId(),doc,term,type:category,meaning:meaning.trim(),scope:'Learner-supplied contextual interpretation; not independently verified.'};persist({historicalReference:{...store,terms:[...custom,item]}});setTerm('');setMeaning('');setStatus('Personal term indexed against exact source text.');};
 const exportIndex=()=>classicalDownload(['HISTORICAL REFERENCE INDEX','Editorial references and personal annotations are distinguished. Exact matching is not automatic entity recognition.','',entry.title,researchCitation(entry),entry.text,'',...hits.flatMap(x=>[x.term+' | '+x.type+' | '+x.origin,x.meaning,x.scope,'UTF-16 offsets: '+x.offsets.join(', '),x.ref||'','']),'CHRONOLOGY (nominal era-year correspondence only)',...HIST_CHRONOLOGY.map(x=>x.original+' | '+x.year+' | '+x.basis),'Era reference: '+ERA_REFERENCE,'Calendar caution: '+ERA_METHOD].join('\n'),'historical-reference-index.txt');
 return <section style={classicalCard}><h2>Historical reference desk</h2><p>Names, offices, institutional language and dates in the historical corpus. This is a curated reference index and exact-string concordance, not a comprehensive biographical database or automatic named-entity recognition.</p>
 <div style={{display:'flex',flexWrap:'wrap',gap:8,marginBottom:12}}>{[['index','Names and institutions'],['chronology','Reign chronology'],['terms','Document terminology']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>{setTab(id);setStatus('');}}>{label}</ClassicalButton>)}</div>
 {tab==='index'&&<><h3>Source-linked historical references</h3><label>Search historical references<input aria-label="Search historical references" style={classicalField} value={query} onChange={e=>setQuery(e.target.value)}/></label><label>Reference category<select aria-label="Reference category" style={classicalField} value={filter} onChange={e=>setFilter(e.target.value)}>{['All categories',...new Set(entries.map(x=>x.type))].map(x=><option key={x}>{x}</option>)}</select></label><p role="status">{matches.length} matching historical references</p>
 {matches.map((x,i)=>{const p=EXTENDED_CORPUS.find(p=>p.id===x.doc);return <article key={x.id||x.doc+x.term+i} style={{borderTop:'1px solid #44403c',padding:'10px 0'}}><h4 lang="zh-Hant">{x.term}</h4><p>{x.type} · {x.origin}</p><p>{x.meaning}</p><p>{x.scope}</p><p><a href={p.url} target="_blank" rel="noreferrer">{p.work}</a> · {p.locator}</p>{x.ref&&<p>Additional reference: <a href={x.ref} target="_blank" rel="noreferrer">{x.refLabel}</a></p>}<ClassicalButton onClick={()=>{setDoc(p.id);setTab('terms');}}>Open document terminology: {x.term}</ClassicalButton></article>;})}</>}
 {tab==='chronology'&&<><h3>Qing nominal reign-year reference</h3><p>Era numbering starts with the first nominal year, not necessarily accession. This tool does not convert lunar months, leap months or days, and an era year may extend into the next Gregorian calendar year.</p><label>Qing era<select aria-label="Qing era" style={classicalField} value={era} onChange={e=>{setEra(e.target.value);setYear('1');}}>{QING_ERAS.map(x=><option key={x[0]} value={x[0]}>{x[0]} · {x[1]}</option>)}</select></label><label>Era year<input aria-label="Era year" type="number" min="1" max={eraEntry[3]-eraEntry[2]+1} style={classicalField} value={year} onChange={e=>setYear(e.target.value)}/></label>
 {validYear?<p role="status">{era} {n} = {eraEntry[2]+n-1} (nominal Gregorian year)</p>:<p role="alert">Enter an integer era year from 1 to {eraEntry[3]-eraEntry[2]+1}.</p>}
 <p><a href={ERA_REFERENCE} target="_blank" rel="noreferrer">Qing reign names and dates — Empire at the Margins, Notes to Readers</a> · <a href={ERA_METHOD} target="_blank" rel="noreferrer">Calendar caveat — Tristan G. Brown, Laws of the Land</a></p>
 <h3>Document chronology</h3>{HIST_CHRONOLOGY.map(x=>{const p=EXTENDED_CORPUS.find(p=>p.id===x.doc);return <article key={x.doc}><h4>{x.year} · {p.title}</h4><p>{x.original}</p><p>{x.basis}</p><a href={p.url} target="_blank" rel="noreferrer">{p.work}</a></article>;})}</>}
 {tab==='terms'&&<><h3>Document terminology concordance</h3><label>Terminology document<select aria-label="Terminology document" style={classicalField} value={doc} onChange={e=>{setDoc(e.target.value);setTerm('');setMeaning('');setStatus('');}}>{EXTENDED_CORPUS.map(p=><option key={p.id} value={p.id}>{p.title}</option>)}</select></label><ClassicalLibrarySource entry={entry}/><ClassicalChinese>{entry.text}</ClassicalChinese><p role="status">{hits.length} indexed terms in this document</p>
 {hits.map((x,i)=><article key={x.id||x.term+i} style={{borderTop:'1px solid #44403c',padding:'10px 0'}}><h4>{x.term} · {x.offsets.length} occurrence{x.offsets.length===1?'':'s'}</h4><p>{x.meaning}</p><p>{x.origin} · UTF-16 offsets: {x.offsets.join(', ')}</p>{x.id&&<ClassicalButton onClick={()=>persist({historicalReference:{...store,terms:custom.filter(t=>t.id!==x.id)}})}>Remove personal term</ClassicalButton>}</article>)}
 <h3>Index a personal term</h3><form onSubmit={add}><label>Exact source term<input aria-label="Exact source term" required style={classicalField} value={term} onChange={e=>setTerm(e.target.value)}/></label>{term&&!termOccurrences(entry.text,term).length&&<p role="alert">Term does not occur exactly in this transcription.</p>}<label>Term category<select aria-label="Term category" style={classicalField} value={category} onChange={e=>setCategory(e.target.value)}>{['Personal term','Person','Office','Title','Place','Institutional language'].map(x=><option key={x}>{x}</option>)}</select></label><label>Contextual term note<textarea aria-label="Contextual term note" required style={classicalField} rows={3} value={meaning} onChange={e=>setMeaning(e.target.value)}/></label><button type="submit" style={classicalBtn} disabled={!term.trim()||!meaning.trim()||!termOccurrences(entry.text,term).length}>Save personal terminology</button></form></>}
 {status&&<p role="status">{status}</p>}<div style={{marginTop:16}}><ClassicalButton onClick={exportIndex}>Export historical reference index (.txt)</ClassicalButton></div>
 </section>;
};


/* v0.8 unified scholarly reader. Existing study records are shared, never
   duplicated; the reserved recall passage is deliberately excluded. */
const SCHOLAR_DOCUMENTS=[...PHILO_PASSAGES.map(p=>({...p,period:'Qing',genre:p.id==='lin-1839-trade'?'Diplomatic correspondence':'Administrative / legal memorial'})),...EXTENDED_CORPUS];
const scholarNotes=data=>data.scholarNotes&&typeof data.scholarNotes==='object'&&!Array.isArray(data.scholarNotes)?data.scholarNotes:{};
const scholarGlosses=p=>[...PHILO_GLOSSARY.filter(g=>g.passage===p.id).map(g=>({term:g.term,quote:g.quote,meaning:g.sense,caution:g.caution})),...(p.vocab||[]).map(([term,meaning])=>({term,quote:term,meaning,caution:'Contextual editorial gloss; other occurrences may have different meanings.'}))];
const scholarSearch=(q)=>SCHOLAR_DOCUMENTS.flatMap(p=>{const offsets=termOccurrences(p.text,q);return offsets.length?[{p,offsets}]:[];});
/* Shared source-range lookup. UTF-16 offsets always refer to original text. */
const lookupIgnorable=c=>/[\p{P}\s]/u.test(c);
const lookupUnits=text=>{const out=[];let start=0;for(const char of text){out.push({char,start,end:start+char.length});start+=char.length;}return out;};
const lookupAlign=(source,display)=>{
 const originals=lookupUnits(source).filter(u=>!lookupIgnorable(u.char)),shown=lookupUnits(display).filter(u=>!lookupIgnorable(u.char));
 if(originals.length!==shown.length||originals.some((u,i)=>u.char!==shown[i].char))return null;
 let i=0;return lookupUnits(display).map(u=>lookupIgnorable(u.char)?{...u,source:null}:{...u,source:originals[i++]});
};
const lookupRange=(source,start,end)=>({start,end,text:source.slice(start,end)});
const lookupAdjust=(source,range,delta)=>{
 const units=lookupUnits(source).filter(u=>!lookupIgnorable(u.char));const first=units.findIndex(u=>u.start>=range.start),last=units.findLastIndex(u=>u.end<=range.end);
 if(first<0||last<first)return range;
 const next=Math.max(first,Math.min(units.length-1,last+delta));return lookupRange(source,range.start,units[next].end);
};
const lookupNormalize=s=>String(s||'').normalize('NFKC').toLowerCase().trim();
const lookupPinyin=s=>lookupNormalize(s).normalize('NFD').replace(/\u0308/g,'v').replace(/[\u0300-\u036f]/g,'').replace(/u:/g,'v').replace(/[1-5\s'-]/g,'');
const lookupRank=(e,query)=>{
 const q=lookupNormalize(query);if(!q)return {rank:9,label:'Browse'};
 const term=lookupNormalize(e.term),alias=lookupNormalize(e.aliases),reading=lookupNormalize(e.reading),meaning=lookupNormalize(e.meaning);
 if(term===q)return {rank:0,label:'Exact phrase'};
 if(alias&&alias===q)return {rank:1,label:'Script variant'};
 if(/^[a-züvāáǎàēéěèīíǐìōóǒòūúǔùǖǘǚǜ0-9 :'-]+$/i.test(q)&&reading&&lookupPinyin(reading)===lookupPinyin(q))return {rank:2,label:'Pinyin'};
 if(term.includes(q)||alias.includes(q))return {rank:3,label:'Partial expression'};
 if(e.kind==='grammar'&&reading.includes(q))return {rank:3,label:'Grammar name'};
 if(e.kind==='dictionary'&&reading.includes(q))return {rank:3,label:'Partial reading'};
 if(meaning.includes(q))return {rank:4,label:'English-only match'};
 if(e.kind==='grammar'&&e.questions){const words=q.match(/[a-z]+/g)||[];const useful=words.filter(w=>!['how','do','i','say','a','the','is','to','can','use','something','what','in','chinese'].includes(w));if(lookupNormalize(e.questions).includes(q)||useful.length&&useful.every(w=>lookupNormalize(e.questions+' '+e.meaning+' '+e.reading).includes(w)))return {rank:5,label:'English grammar question'};}
 return null;
};
const useReferenceEntries=packId=>{
 const [state,setState]=useState({loading:true,entries:[],installed:false});
 useEffect(()=>{let active=true,n=0;const d=PACK_CATALOG.find(x=>x.id===packId);const refresh=async()=>{const ticket=++n;if(!d){setState({loading:false,entries:[],installed:false});return;}setState(s=>({...s,loading:true}));const [pub,priv]=await Promise.allSettled([packRead(d),privateRead(d)]);if(!active||ticket!==n)return;const p=pub.status==='fulfilled'?pub.value:null,v=priv.status==='fulfilled'?priv.value:null;setState({loading:false,entries:[...(p?.data.entries||[]),...(v?.data.entries||[])],installed:!!p,error:pub.status==='rejected'||priv.status==='rejected'});};refresh();const c=typeof BroadcastChannel==='function'?new BroadcastChannel(PACK_DB):null;if(c)c.onmessage=refresh;window.addEventListener('focus',refresh);window.addEventListener('athenaeum-pack-change',refresh);return()=>{active=false;c?.close();window.removeEventListener('focus',refresh);window.removeEventListener('athenaeum-pack-change',refresh);};},[packId]);
 return state;
};
/* Original contrasts: stable IDs; no answers in a queued learner record. */
/* First contextual grammar slice: original examples; narrow candidates and annotations. */
const GRAMMAR_USES=[
 {
  "id": "use-le-event",
  "name": "Verb-following 了",
  "goal": "Describe an event",
  "meaning": "Presents the action as a bounded event, not merely past tense.",
  "clue": "了 follows an action verb before its quantified object.",
  "example": "她借了两本杂志。",
  "translation": "She borrowed two magazines.",
  "contrast": "她借书了。 Final 了 may present a newly relevant situation.",
  "fresh": "他订了三张票。 What does 了 do here?",
  "answer": "It follows 订 and precedes the quantified object, marking a bounded event.",
  "source": "Ross et al. 2024, §4.12, p. 21",
  "requires": [
   "mg-aspect"
  ]
 },
 {
  "id": "use-le-change",
  "name": "Clause-final 了",
  "goal": "Describe a new situation",
  "meaning": "Signals a changed or newly relevant situation.",
  "clue": "A state predicate precedes the clause-final particle.",
  "example": "天黑了。",
  "translation": "It is dark now.",
  "contrast": "天很黑。 Describes a state without announcing a change.",
  "fresh": "水凉了。 What is newly relevant?",
  "answer": "The water is now cool; final 了 presents the new situation.",
  "source": "Aspect construal in Mandarin, Linguistics (2022), https://doi.org/10.1515/ling-2020-0198",
  "requires": [
   "mg-aspect"
  ]
 },
 {
  "id": "use-ba-result",
  "name": "把 + affected object + result",
  "goal": "Say what happens to an object",
  "meaning": "Brings an affected object before the verb and specifies what happens to it.",
  "clue": "把 introduces a recognisable object followed by an action and result.",
  "example": "请把窗户关上。",
  "translation": "Please close the window.",
  "contrast": "请关窗户。 Ordinary verb-object order without an explicit result complement.",
  "fresh": "她把杯子洗干净了。 Identify the affected object and result.",
  "answer": "杯子 is affected; 洗干净 specifies the result.",
  "source": "Ross et al. 2024, §§20.1–20.2, pp. 126–127",
  "requires": [
   "mg-disposal"
  ]
 },
 {
  "id": "use-bei-agent",
  "name": "被 + agent + action",
  "goal": "Describe what happened to something",
  "meaning": "Makes the affected participant the subject and introduces the agent before the action.",
  "clue": "被 precedes an agent and a following action.",
  "example": "门被风吹开了。",
  "translation": "The door was blown open by the wind.",
  "contrast": "风吹开了门。 Active wording makes the wind the subject.",
  "fresh": "文件被同事删掉了。 Who acted on what?",
  "answer": "同事 acted; 文件 was affected.",
  "source": "Ross et al. 2024, §21.1, p. 132",
  "requires": [
   "mg-passive"
  ]
 },
 {
  "id": "use-de-noun",
  "name": "Modifier 的 noun",
  "goal": "Describe or identify a thing",
  "meaning": "Links a modifier to the noun it describes.",
  "clue": "A recognised modifier precedes 的 and a noun follows.",
  "example": "我喜欢新买的茶杯。",
  "translation": "I like the newly bought teacup.",
  "contrast": "茶杯很新。 The adjective is a predicate, not a noun modifier.",
  "fresh": "桌上有我写的信。 What is the head noun?",
  "answer": "信 is the head noun; 我写的 describes which letter.",
  "source": "Ross et al. 2024, §9.2, p. 48",
  "requires": [
   "mg-nominal"
  ]
 },
 {
  "id": "use-de-degree",
  "name": "Verb 得 degree complement",
  "goal": "Describe how an action is performed",
  "meaning": "Links an action to its manner or degree.",
  "clue": "得 follows a recognised action and introduces a degree expression.",
  "example": "她唱得很轻。",
  "translation": "She sings very softly.",
  "contrast": "她轻轻地唱。 The manner expression precedes the verb.",
  "fresh": "他写得很慢。 Why is 得 after 写?",
  "answer": "The complement describes how slowly he writes.",
  "source": "Oxford CTCFL Elementary Chinese Grammar, aspect 了 section point 7: https://www.ctcfl.ox.ac.uk/materials_lang-work_grammar-database_grammar-database/",
  "requires": [
   "mg-degree"
  ]
 },
 {
  "id": "use-guo-experience",
  "name": "Verb 过 experiential aspect",
  "goal": "Talk about experience",
  "meaning": "Indicates previous experience of an action.",
  "clue": "过 follows a recognised action verb.",
  "example": "我读过那篇文章。",
  "translation": "I have read that article before.",
  "contrast": "我读了那篇文章。 Presents a particular reading event.",
  "fresh": "她去过成都。 Is this a dated visit or experience?",
  "answer": "Experience of having been to Chengdu; no specific visit is dated.",
  "source": "Oxford CTCFL Elementary Chinese Grammar, section 32: https://www.ctcfl.ox.ac.uk/materials_lang-work_grammar-database_grammar-database/",
  "requires": [
   "mg-experiential"
  ]
 },
 {
  "id": "use-zai-repeat",
  "name": "Prospective 再",
  "goal": "Repeat something later",
  "meaning": "Places another occurrence of an action in a prospective frame.",
  "clue": "A future-time expression or request precedes 再 and an action follows.",
  "example": "下周再讨论。",
  "translation": "Discuss it again next week.",
  "contrast": "昨天又讨论了。 Reports a recurrence that already took place.",
  "fresh": "明早___打电话。 Choose 再 or 又 for a neutral request to call again.",
  "answer": "再: this is prospective. 又 can have other future uses in different contexts.",
  "source": "WordSwing, 又 or 再: https://hsk.wordswing.com/grammar/you-zai-again/",
  "requires": [
   "mg-repeat"
  ]
 },
 {
  "id": "use-cause-pair",
  "name": "因为 … 所以 …",
  "goal": "Explain a reason and consequence",
  "meaning": "Connects a stated cause to its consequence.",
  "clue": "因为 introduces a reason; 所以 introduces the consequence before the sentence boundary.",
  "example": "因为路太滑，所以我们走得很慢。",
  "translation": "Because the road was slippery, we walked slowly.",
  "contrast": "路太滑，我们走得很慢。 The causal link is implicit.",
  "fresh": "___电梯坏了，___我们走楼梯。 Supply causal connectives.",
  "answer": "因为 introduces the reason; 所以 introduces the consequence.",
  "source": "Settemila Lingue, Conjunctions in Mandarin Chinese: https://settemilalingue.com/en/languages/zh/grammar/conjunctions",
  "requires": [
   "mg-cause"
  ]
 },
 {
  "id": "use-topic-object",
  "name": "Object topic–comment",
  "goal": "Put the topic first",
  "meaning": "Presents an object as topic before a comment about it.",
  "clue": "In the annotated example, a fronted object is followed by a separate subject and a verb with understood object.",
  "example": "这份报告，我已经读过。",
  "translation": "As for this report, I have already read it.",
  "contrast": "我已经读过这份报告。 Ordinary subject–verb–object order.",
  "fresh": "那张照片，我还没看。 Which part is the topic?",
  "answer": "那张照片 is the topic and understood object of 看.",
  "source": "Dingxu Shi, Topic and topic-comment constructions in Mandarin Chinese, Language 76(2), 2000, abstract: https://www.cambridge.org/core/journals/language/article/abs/topic-and-topiccomment-constructions-in-mandarin-chinese/8043374775B0B35F644533F2A4D4BB33",
  "requires": [
   "mg-experiential"
  ]
 }
];

const GRAMMAR_RULES=[
 ['use-le-event',/(买|看|读|写|吃|喝|借|订|购买|获得)(了)([一二三四五六七八九十两\d]+[本个张杯份篇页碗件][\p{Script=Han}]{1,6})/dgu,['Action','Aspect particle','Quantified object']],
 ['use-le-change',/(冷|热|晚|黑|凉|暖和|下雨)(了)(?=[，。！？；,!?;\n]|$)/dgu,['State','Final particle']],
 ['use-ba-result',/(把)(这本书|那本书|书|门|窗户|杯子|文件|报告|衣服)(关上|打开|洗干净|放在|放到|写完|删掉|看完|拿走)/dgu,['Object marker','Affected object','Action / result']],
 ['use-bei-agent',/(被)(风|雨|同事|老师|他|她|他们|别人)(吹开|吹倒|删掉|拿走|批评|打破|弄坏)/dgu,['Passive marker','Agent','Action / result']],
 ['use-de-noun',/(我写|新买|他买|她写|漂亮|红色|我|你|他|她)(的)(茶杯|信|书|衣服|报告|老师|朋友|车)/dgu,['Modifier','Linker','Head noun']],
 ['use-de-degree',/(跑|唱|写|走|说|学|做)(得)((?:很|太|非常|特别)?(?:快|慢|好|轻|清楚|认真))/dgu,['Action','Complement linker','Degree']],
 ['use-guo-experience',/(读|看|去|吃|学|见|听|坐)(过)(?=[\p{Script=Han}，。！？；,!?;]|$)/dgu,['Action','Experience marker']],
 ['use-zai-repeat',/(明天|明早|下周|下次|以后|请)(?:我们|我|你)?(再)(试|讨论|说|来|去|打电话|看|做)/dgu,['Prospective frame','Recurrence','Action']],
 ['use-cause-pair',/(因为)([^。！？；，,\n]{2,35})[，,]?(所以)([^。！？；，,\n]{2,35})/dgu,['Cause marker','Reason','Consequence marker','Result']]
];
const GRAMMAR_ANNOTATIONS=[
 {text:'这份报告，我已经读过',id:'use-topic-object',parts:[['这份报告','Topic / understood object'],['我已经读过','Comment']]},
 {text:'那张照片，我还没看',id:'use-topic-object',parts:[['那张照片','Topic / understood object'],['我还没看','Comment']]}
];
const grammarMatches=(source,range,whole=false)=>{
 const out=[];const add=(id,spans,confidence='Contextual candidate')=>{const use=GRAMMAR_USES.find(u=>u.id===id);if(!use||!spans.length)return;if(!whole&&range&&!spans.some(p=>p.start<range.end&&p.end>range.start))return;out.push({use,spans,confidence});};
 for(const [id,re,labels] of GRAMMAR_RULES){for(const m of source.matchAll(re)){const spans=m.indices.slice(1).map(([start,end],i)=>({start,end,label:labels[i],text:source.slice(start,end)}));if(id==='use-guo-experience'&&/^[去来往桥马路]/.test(source.slice(spans[1].end)))continue;add(id,spans);}}
 for(const a of GRAMMAR_ANNOTATIONS){let at=0;while((at=source.indexOf(a.text,at))>=0){let cursor=at;const spans=a.parts.map(([text,label])=>{const i=source.indexOf(text,cursor);cursor=i+text.length;return {start:i,end:cursor,text,label};});add(a.id,spans,'Annotated occurrence');at+=a.text.length;}}
 for(const m of source.matchAll(/(走|来|去|吃|看|写|买|读|喝)(了)(?=[。！？；，,!?;\n]|$)/dgu)){const spans=m.indices.slice(1).map(([start,end],i)=>({start,end,text:source.slice(start,end),label:i?'Ambiguous particle':'Action'}));add('use-le-event',spans,'Ambiguous — context needed');add('use-le-change',spans,'Ambiguous — context needed');}
 return out.sort((a,b)=>a.spans[0].start-b.spans[0].start);
};

const LOOKUP_CONTRASTS=[
 ...GRAMMAR_USES.map(u=>({id:u.id,packId:'modern-mandarin-reference',terms:[],requires:u.requires,title:u.name,ex:u.fresh,answer:u.answer,source:u.source})),
 {id:'repeat',packId:'modern-mandarin-reference',terms:['再','又'],requires:['m-zai','m-you'],title:'再 / 又',ex:'明天我们___讨论这个问题。',answer:'再: tomorrow frames a future recurrence. 又 commonly presents recurrence as occurring or already established.',source:'Constructed example; Ross et al. 2024, ch. 15 (reference guide).'},
 {id:'three-de',packId:'modern-mandarin-reference',terms:['的','地','得'],requires:['m-de-noun','m-de-manner','m-de-degree'],title:'的 / 地 / 得',ex:'他跑___很快。',answer:'得: the degree complement follows the verb. 的 modifies a noun; 地 links a pre-verbal manner expression.',source:'Constructed example; Ross et al. 2024, ch. 9 and verb phrases.'},
 {id:'modal',packId:'modern-mandarin-reference',terms:['会','會','能','可以'],requires:['m-hui','m-neng','m-keyi'],title:'会 / 能 / 可以',ex:'我___游泳，可是今天受伤了，不能下水。',answer:'会 most directly expresses learned ability; 能 expresses capacity under the circumstances; 可以 often expresses permission or feasibility.',source:'Constructed example; Liu, Pan and Gu 2021, auxiliary verbs.'},
 {id:'zhi',packId:'classical-chinese-reference',terms:['之'],requires:['d-zhi'],title:'之: object pronoun / attributive linker / go to',ex:'見之而往。 Explain 之 in this constructed clause.',answer:'之 follows the verb 見 and functions as its object, unlike 國之法 (linker) or 之楚 (go to Chu). The referent is not specified.',source:'Original constructed illustration; not a historical quotation.'},
 {id:'wu-yi',packId:'classical-chinese-reference',terms:['無以','以','無'],requires:['d-wu-yi','d-yi'],title:'無以 / ordinary negation',ex:'無以報恩。 Explain the force of 無以.',answer:'There is no means to repay the kindness; the construction expresses lack of means, not merely that an act does not occur.',source:'Original constructed illustration; not a historical quotation.'}
];
const lookupStudyEmpty=()=>({notes:{},gaps:[],contrasts:{}});
const lookupStudyState=data=>data?.lookupStudy||lookupStudyEmpty();
const lookupOccurrenceKey=(packId,documentId,source,range)=>JSON.stringify([packId,documentId,cnSenseSuffix(source),range.start,range.end]);
const lookupContrastKey=c=>c.packId+':'+c.id;
const lookupContrastAvailable=(c,entries)=>c.requires.every(id=>entries.some(e=>e.id===id));
const useLookupArchive=(data,persist)=>{
 const [local,setLocal]=useState(()=>classicalRead()),[error,setError]=useState('');
 useEffect(()=>{if(data)return;const refresh=()=>setLocal(classicalRead());window.addEventListener('storage',refresh);window.addEventListener('focus',refresh);return()=>{window.removeEventListener('storage',refresh);window.removeEventListener('focus',refresh);};},[data]);
 const state=lookupStudyState(data||local.data);
 const write=next=>{if(data&&persist){persist({lookupStudy:next});return true;}
  try{const current=classicalRead();if(current.error||current.raw!==local.raw)throw Error('Archive changed or is invalid; reopen the lookup before saving.');const nextData=archiveValidate({...current.data,lookupStudy:next});const raw=JSON.stringify(nextData);localStorage.setItem(CLASSICAL_KEY,raw);setLocal({data:nextData,raw,error:''});setError('');return true;}catch(e){setError(e.message||'Local save failed.');return false;}};
 return {state,write,error:error||(!data?local.error:'')};
};
const LookupStudyActions=({packId,source,range,documentId,entries,data,persist,results=[]})=>{
 const ctx=React.useContext(OfflineStudyContext),store=useLookupArchive(data,persist);
 const [draft,setDraft]=useState(''),[gap,setGap]=useState(''),[status,setStatus]=useState('');
 const state=store.state,key=range?lookupOccurrenceKey(packId,documentId,source,range):'',existing=state.notes[key];
 useEffect(()=>{setDraft(existing?.note||'');},[key,existing?.note]);
 useEffect(()=>{setGap('');setStatus('');},[key]);
 const canSave=!store.error&&(!data||ctx?.saved),context=range?source.slice(Math.max(0,range.start-24),Math.min(source.length,range.end+24)):'';
 const noteRecord=()=>({packId,documentId,start:range.start,end:range.end,quote:range.text,context,note:draft,preferred:existing?.preferred||'',sourceFingerprint:cnSenseSuffix(source)});
 const saveNote=(preferred)=>{if(!range||!canSave)return;const item={...noteRecord(),...(preferred?{preferred}:{})};if(store.write({...state,notes:{...state.notes,[key]:item}}))setStatus(preferred?'Source preference saved for this occurrence.':'Occurrence note and example saved.');};
 const contrasts=LOOKUP_CONTRASTS.filter(c=>c.packId===packId&&range&&c.terms.some(t=>range.text.includes(t))&&lookupContrastAvailable(c,entries));
 return <section style={{borderTop:'1px solid #57534e',paddingTop:10,marginTop:12}}><h4>Personal study</h4>{range&&<><label>Occurrence note<textarea aria-label="Occurrence note" style={classicalField} value={draft} onChange={e=>setDraft(e.target.value)}/></label><ClassicalButton disabled={!canSave} onClick={()=>saveNote()}>Save example and note</ClassicalButton>{existing&&<p>Saved occurrence: {existing.quote} · {existing.start}–{existing.end}{existing.preferred?' · Preferred sense: '+existing.preferred:''}</p>}{results.filter(x=>x.m.rank<=2).slice(0,6).map(({e})=><ClassicalButton key={e.id} disabled={!canSave} onClick={()=>saveNote(e.id)}>Prefer {e.term} · {e.id}</ClassicalButton>)}</>}
 <label>Missing or unhelpful entry (optional explanation)<textarea aria-label="Lookup gap explanation" style={classicalField} value={gap} onChange={e=>setGap(e.target.value)}/></label><ClassicalButton disabled={!range||!canSave} onClick={()=>{if(store.write({...state,gaps:[...state.gaps,{id:dossierNewId(),packId,documentId,quote:range.text,context,comment:gap,at:new Date().toISOString()}]})){setGap('');setStatus('Private lookup gap recorded. No review created.');}}}>Flag lookup gap</ClassicalButton>
 {contrasts.map(c=><article key={c.id}><h4>Curated contrast: {c.title}</h4><p>{c.answer}</p><ClassicalButton disabled={!canSave||!!state.contrasts[lookupContrastKey(c)]} onClick={()=>{const k=lookupContrastKey(c);if(store.write({...state,contrasts:{...state.contrasts,[k]:{packId:c.packId,contrastId:c.id,documentId,quote:range.text,context,dueAt:Date.now(),history:[]}}}))setStatus('One contrast review queued.');}}>{state.contrasts[lookupContrastKey(c)]?'Contrast already queued':'Practise contrast later'}</ClassicalButton></article>)}
 {status&&<p role="status">{status}</p>}{store.error&&<p role="alert">{store.error}</p>}</section>;
};
const LookupReviewDesk=({data,persist})=>{
 const ctx=React.useContext(OfflineStudyContext),state=lookupStudyState(data),[packId,setPackId]=useState('classical-chinese-reference'),[selected,setSelected]=useState(''),[attempt,setAttempt]=useState(''),[revealed,setRevealed]=useState(false),[busy,setBusy]=useState(false),[status,setStatus]=useState('');
 const ref=useReferenceEntries(packId),cards=Object.entries(state.contrasts).filter(([,v])=>v.packId===packId),record=state.contrasts[selected],c=LOOKUP_CONTRASTS.find(c=>c.packId===packId&&c.id===record?.contrastId),ready=!!c&&ref.installed&&!ref.loading&&lookupContrastAvailable(c,ref.entries);
 useEffect(()=>{setRevealed(false);setAttempt('');},[selected,packId]);
 const grade=async rating=>{if(!ready||!revealed||!attempt.trim()||!ctx?.saved||busy||record.dueAt>Date.now())return;setBusy(true);try{const descriptor=PACK_CATALOG.find(d=>d.id===packId),fresh=await packRead(descriptor);if(!fresh||!lookupContrastAvailable(c,fresh.data.entries)){setRevealed(false);setStatus('Review paused — pack unavailable.');return;}const now=Date.now(),dueAt=now+(rating==='again'?1:7)*86400000;persist({lookupStudy:{...state,contrasts:{...state.contrasts,[selected]:{...record,dueAt,history:[...record.history,{at:new Date(now).toISOString(),rating,attempt,dueAt}]}}}});setRevealed(false);setAttempt('');setStatus('Review recorded.');}catch{setStatus('Review paused — pack cannot be verified.');}finally{setBusy(false);}};
 return <section style={classicalCard}><h2>Lookup study</h2><label>Study language<select aria-label="Study language" style={classicalField} value={packId} onChange={e=>{setPackId(e.target.value);setSelected('');}}><option value="classical-chinese-reference">Classical Chinese</option><option value="modern-mandarin-reference">Modern Mandarin</option></select></label><h3>Contrast reviews</h3>{cards.map(([k,v])=><ClassicalButton key={k} onClick={()=>setSelected(k)}>{v.contrastId} · {ref.installed&&!ref.loading?'Review':'Paused — pack unavailable'}</ClassicalButton>)}
 {record&&c&&<article><h4>{c.title}</h4>{ready?<><p>{c.ex}</p><p>{c.source}</p><label>Your contrast answer<textarea aria-label="Your contrast answer" style={classicalField} value={attempt} onChange={e=>{setAttempt(e.target.value);setRevealed(false);}}/></label><ClassicalButton disabled={!attempt.trim()||record.dueAt>Date.now()} onClick={()=>setRevealed(true)}>Reveal contrast answer</ClassicalButton>{revealed&&<><p>{c.answer}</p><p>Original occurrence: {record.context}</p><ClassicalButton disabled={busy||!ctx?.saved} onClick={()=>grade('again')}>Review again</ClassicalButton><ClassicalButton disabled={busy||!ctx?.saved} onClick={()=>grade('good')}>Recall successful</ClassicalButton></>}<p>Review events: {record.history.length}</p></>:<p>Review paused — pack unavailable. Progress retained.</p>}</article>}
 <h3>Private lookup gaps</h3>{state.gaps.filter(g=>g.packId===packId).map(g=><article key={g.id}><strong>{g.quote}</strong><p>{g.comment}</p><p>{g.context}</p><ClassicalButton disabled={!ctx?.saved} onClick={()=>persist({lookupStudy:{...state,gaps:state.gaps.filter(x=>x.id!==g.id)}})}>Resolve gap</ClassicalButton></article>)}<h3>Saved occurrence notes</h3>{Object.values(state.notes).filter(n=>n.packId===packId).map((n,i)=><article key={i}><strong>{n.quote}</strong><p>{n.note}</p><p>{n.context}</p></article>)}{status&&<p role="status">{status}</p>}</section>;
};
const lookupContextCue=(packId,source,range)=>{
 if(!range)return null;const before=source.slice(Math.max(0,range.start-10),range.start),after=source.slice(range.end,range.end+10),term=range.text;
 if(packId==='modern-mandarin-reference'){
  if(term==='了'&&/(买|看|读|写|吃|喝|获得|獲得)$/.test(before)&&/^[一二三四五六七八九十两兩数數\d本个個页頁书書饭飯水奖獎诺諾]/.test(after))return {id:'m-le-aspect',why:'The particle follows an action verb and precedes its object or quantity.'};
  if(term==='了'&&/(冷|热|熱|晚|暖和|下雨)$/.test(before)&&/^(?:[。！？；，]|$)/.test(after))return {id:'m-le-change',why:'The particle is clause-final after a state or weather predicate.'};
  if(term==='再'&&/明天|下次|以后|以後|请|請/.test(before))return {id:'m-zai',why:'A future-time expression or request frames the recurrence prospectively.'};
  if(term==='又'&&/昨天|刚才|剛才/.test(before))return {id:'m-you',why:'A past-time expression frames the recurrence as already occurring.'};
 }
 if(packId==='classical-chinese-reference'&&term==='之'){
  if(/知$|見$|见$|報$|报$/.test(before))return {id:'d-zhi',why:'之 immediately follows a transitive verb; an object-pronoun reading is plausible, not certain without wider context.'};
  if(/國$|国$|民$/.test(before)&&/^法|^心|^憂|^忧/.test(after))return {id:'d-zhi',why:'之 connects two nominal expressions; an attributive reading is plausible here.'};
 }
 return null;
};
const CompareLookup=({packId,query})=>{const other=packId==='classical-chinese-reference'?'modern-mandarin-reference':'classical-chinese-reference',ref=useReferenceEntries(other);const results=useMemo(()=>ref.entries.map(e=>({e,m:lookupRank(e,query)})).filter(x=>x.m&&x.m.rank<=2&&x.e.kind==='dictionary').sort((x,y)=>x.m.rank-y.m.rank).slice(0,12),[ref.entries,query]);return <div><h4>Separate comparison: {other==='modern-mandarin-reference'?'Modern Mandarin':'Classical Chinese'}</h4>{!ref.installed&&<p>Comparison pack not installed.</p>}{results.map(({e})=><p key={e.id}><strong>{e.term}</strong> — {e.meaning} <small>{e.source}</small></p>)}</div>;};
// Source-linked examples: explicit contextual classifications, never inferred
// solely from a repeated string. Multiple clauses in one work are not separate attestations.
const LOOKUP_HISTORICAL_EXAMPLES=[
 {doc:'analects-217',quote:'知之爲知之',terms:['之','知之'],links:['d-zhi'],use:'Object pronoun after 知; the object is what one knows.'},
 {doc:'mencius-1a7',quote:'王之不王',terms:['之','王之不王'],links:['d-zhi','g-embedded'],use:'之 embeds a subject-predicate expression.'},
 {doc:'mencius-1a7',quote:'北海之類',terms:['之','之類'],links:['d-zhi','g-linker'],use:'Attributive or relational 之.'},
 {doc:'shiji-chen-she',quote:'之壟上',terms:['之','之壟上'],links:['d-zhi'],use:'Verbal 之: go to a location; Chen She is the understood subject.'},
 {doc:'shiji-chen-she',quote:'久之',terms:['之','久之'],links:['d-zhi'],use:'Temporal expression; do not treat it as the preceding directional verb.'},
 {doc:'shiji-chen-she',quote:'苟富貴無相忘',terms:['苟','無'],links:['g-conditional','g-prohibition'],use:'Hypothetical condition followed by an injunction.'},
 {doc:'xunzi-learning',quote:'不積蹞歩無以致千里',terms:['無以','以'],links:['d-wu-yi','g-means'],use:'Lack of means in the consequence of a juxtaposed condition.'},
 {doc:'justice-1907',quote:'若以省併繁文之故',terms:['若','以','之故'],links:['g-conditional','g-causal'],use:'Hypothetical premise containing a causal expression.'},
 {doc:'lin-1839-trade',quote:'則無以為命',terms:['無以','則'],links:['d-wu-yi','g-means','g-conditional'],use:'Lack of means to sustain life; consequence of a preceding condition.'},
 {doc:'maizhu-1730-extended',quote:'盤費',terms:['盤費'],links:[],use:'Travel expenses in an official relief plan.'}
];
const lookupHistoricalExamples=(query,ids)=>{const q=lookupNormalize(query);if(!q&&!ids.length)return [];return LOOKUP_HISTORICAL_EXAMPLES.flatMap(x=>{const p=SCHOLAR_DOCUMENTS.find(p=>p.id===x.doc);if(!p||!p.text.includes(x.quote)||!(x.terms.some(t=>lookupNormalize(t)===q)||x.links.some(id=>ids.includes(id))||lookupNormalize(x.use).includes(q)&&q))return [];return [{...x,p}];});};
const lookupConstructionMarkers=e=>e.markers||({'g-conditional':['若','則'],'g-causal':['以','之故'],'g-judgement':['者','也'],'g-nominal':['所'],'g-relative':['者'],'g-linker':['之'],'g-embedded':['之'],'g-object-front':['何以'],'g-passive':['為','所'],'g-concession':['雖','然'],'g-means':['無以'],'g-serial':['而'],'g-question':['乎'],'g-prohibition':['勿','毋']}[e.id]||[]);
const lookupConstructionSpan=(source,range,markers)=>{
 if(!range||!markers.length)return null;
 const before=source.slice(0,range.start),after=source.slice(range.end),boundary=/[。！？；\n]/g;
 const matches=[...before.matchAll(boundary)],start=matches.length?matches[matches.length-1].index+1:Math.max(0,range.start-35),n=after.search(boundary),end=n<0?Math.min(source.length,range.end+45):range.end+n;
 const phrase=source.slice(range.start,range.end),clause=source.slice(start,end);
 if(!markers.some(m=>phrase.includes(m)||m.includes(phrase)&&clause.includes(m)))return null;
 return {start,end,text:clause};
};
const LegacyLookupCard=({packId,source,range,onRange,documentId='',contextGlosses=[],cold=false,data,persist,referentNote=''})=>{
 const ref=useReferenceEntries(packId),[tab,setTab]=useState('sense'),[query,setQuery]=useState(''),[components,setComponents]=useState(false),[filter,setFilter]=useState('');const pane=useRef(null),positions=useRef({});
 const [trace,setTrace]=useState(false),[compare,setCompare]=useState(false);const cue=lookupContextCue(packId,source,range);
 const phrase=range?.text||'';useEffect(()=>{setQuery(phrase);setComponents(false);},[phrase,range?.start,documentId]);
 const entries=ref.entries,results=useMemo(()=>query.trim()?entries.map(e=>({e,m:lookupRank(e,query)})).filter(x=>x.m).sort((x,y)=>x.m.rank-y.m.rank):[],[entries,query]);
 const exact=results.filter(x=>x.m.rank<=2),dictionary=results.filter(x=>x.e.kind==='dictionary').slice(0,24),grammar=useMemo(()=>{const linked=entries.filter(e=>e.kind==='grammar'&&phrase&&lookupConstructionMarkers(e).some(m=>phrase.includes(m)||m===phrase));return [...new Map([...results.filter(x=>x.e.kind==='grammar'),...linked.map(e=>({e,m:{label:'Related construction',rank:1}}))].map(x=>[x.e.id,x])).values()].slice(0,24);},[entries,results,phrase]);
 const [exampleSense,setExampleSense]=useState('');useEffect(()=>setExampleSense(''),[query,packId]);const relatedExamples=packId==='classical-chinese-reference'?lookupHistoricalExamples(exampleSense?'':query,exampleSense?[exampleSense]:[...dictionary,...grammar].filter(x=>x.m.rank<=2).map(x=>x.e.id)):[];
 const switchTab=t=>{positions.current[tab]=pane.current?.scrollTop||0;setTab(t);};useEffect(()=>{if(pane.current)pane.current.scrollTop=positions.current[tab]||0;},[tab]);
 const clue=range?source.slice(Math.max(0,range.start-12),Math.min(source.length,range.end+12)):'';
 if(cold)return null;
 return <section style={{...classicalCard,padding:12,marginTop:12}} aria-label="Shared reference lookup"><h3>Reference lookup</h3>
 <p>{packId==='classical-chinese-reference'?'Classical Chinese':'Modern Mandarin'} · {ref.loading?'Checking downloads…':ref.installed?'Pack installed':'Pack not installed — use Manage packs'}</p>
 {range&&<><p lang="zh">{source.slice(Math.max(0,range.start-10),range.start)}<mark style={{background:'#78350f',color:'#fde68a'}}>{phrase}</mark>{source.slice(range.end,range.end+10)}</p><p>Selected occurrence: {range.start}–{range.end}</p><div style={{display:'flex',gap:6,flexWrap:'wrap'}}><ClassicalButton onClick={()=>onRange?.(lookupAdjust(source,range,-1))} disabled={phrase.length<=1}>Shorter phrase</ClassicalButton><ClassicalButton onClick={()=>onRange?.(lookupAdjust(source,range,1))} disabled={lookupAdjust(source,range,1).end===range.end}>Longer phrase</ClassicalButton></div></>}
 <label>Reference query<input aria-label="Reference query" style={classicalField} value={query} onChange={e=>setQuery(e.target.value)}/></label>{query.trim()&&query!==phrase&&source.includes(query.trim())&&<div><p>Select an occurrence from this source:</p>{termOccurrences(source,query.trim()).slice(0,30).map(i=><ClassicalButton key={i} onClick={()=>onRange?.(lookupRange(source,i,i+query.trim().length))}>{query.trim()} at {i}</ClassicalButton>)}</div>}
 <div style={{display:'flex',gap:6,flexWrap:'wrap'}}>{[['sense','Sense'],['grammar','Grammar'],['examples','Examples'],['source','Source']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>switchTab(id)}>{label}</ClassicalButton>)}</div>
 <div ref={pane} style={{maxHeight:'min(55vh,520px)',overflowY:'auto',overflowWrap:'anywhere',marginTop:8}} tabIndex={0} aria-label="Reference results">
 {tab==='sense'&&<><h4 style={{color:'#86efac'}}>Meaning here — {phrase||query}</h4>{contextGlosses.map((g,i)=><article key={i}><p>{g.meaning}</p><p>{g.caution}</p></article>)}{clue&&<p>Visible context: {clue}. {cue?'Contextual candidate: '+cue.why:exact.length>1?'Several candidate senses; context alone has not resolved them.':'Dictionary candidates are not an automatic contextual interpretation.'}</p>}{cue&&entries.find(e=>e.id===cue.id)&&<p style={{color:'#86efac'}}><strong>Suggested sense:</strong> {entries.find(e=>e.id===cue.id).meaning}</p>}{dictionary.map(({e,m})=><article key={e.id} style={{borderTop:'1px solid #44403c',padding:'8px 0'}}><strong lang="zh">{e.term}</strong> · {e.reading}<p>{m.label}{e.id.startsWith('private-')?' · Private edition':''}</p><p>{e.meaning}</p>{e.register&&<p>Register: {e.register}</p>}{e.collocations&&<p>Collocations: {e.collocations}</p>}<p style={{fontSize:12,overflowWrap:'anywhere'}}>{e.source}{e.locator?' · '+e.locator:''}</p></article>)}{!dictionary.length&&<p>No matching installed sense.</p>}<ClassicalButton onClick={()=>setCompare(v=>!v)}>{compare?'Close language comparison':'Compare with other Chinese pack'}</ClassicalButton>{compare&&<CompareLookup packId={packId} query={query}/>}{phrase.length>1&&<><ClassicalButton onClick={()=>setComponents(v=>!v)}>Character breakdown</ClassicalButton>{components&&Array.from(phrase).filter(c=>!lookupIgnorable(c)).map((c,i)=><div key={i}><strong>{c}</strong>{entries.filter(e=>e.kind==='dictionary'&&e.term===c).slice(0,3).map(e=><p key={e.id}>{e.meaning}</p>)}</div>)}</>}</>}
 {tab==='grammar'&&<><h4 style={{color:'#fde68a'}}>Related grammar</h4>{packId==='classical-chinese-reference'&&referentNote&&<><ClassicalButton onClick={()=>setTrace(v=>!v)}>Trace possible referents</ClassicalButton>{trace&&<p>Editorial interpretation (not certain): {referentNote}</p>}</>}{grammar.map(({e,m})=><article key={e.id}><strong>{e.term}</strong> · {m.label}<p>{e.meaning}</p><p>{e.example} — {e.translation}</p>{lookupConstructionMarkers(e).length>0&&<><p>Construction markers: {lookupConstructionMarkers(e).join(' · ')}</p>{range&&(()=>{const span=lookupConstructionSpan(source,range,lookupConstructionMarkers(e));if(!span)return null;return <p><strong>Candidate construction span ({span.start}–{span.end}): </strong><mark style={{background:'#78350f',color:'#fef3c7'}}>{span.text}</mark></p>;})()}</>}<p>{e.source}</p></article>)}{!grammar.length&&<p>No matching grammar entry. Try an English construction name.</p>}</>}
 {tab==='examples'&&<><label>Example sense or construction<select aria-label="Example sense or construction" style={classicalField} value={exampleSense} onChange={e=>setExampleSense(e.target.value)}><option value="">All related uses</option>{[...new Map([...dictionary,...grammar].map(x=>[x.e.id,x.e])).values()].map(e=><option key={e.id} value={e.id}>{e.term} · {e.meaning.slice(0,80)}</option>)}</select></label><label>Filter examples<input aria-label="Filter examples" style={classicalField} value={filter} onChange={e=>setFilter(e.target.value)}/></label>{[...new Map([...results,...grammar].map(x=>[x.e.id,x])).values()].filter(({e})=>(!exampleSense||e.id===exampleSense)&&e.example&&lookupNormalize([e.example,e.translation,e.term,e.source,e.period,e.genre].join(' ')).includes(lookupNormalize(filter))).slice(0,40).map(({e})=><article key={e.id}><strong>{e.term}</strong><p>{e.example} — {e.translation}</p><p>{e.period|| (packId==='classical-chinese-reference'?'Classical':'Modern')} · {e.genre||'Constructed example'}</p><p>{e.source}</p></article>)}{relatedExamples.filter(x=>lookupNormalize([x.p.period,x.p.genre,x.p.title,x.use,x.quote].join(' ')).includes(lookupNormalize(filter))).map(x=><article key={x.doc+':'+x.quote}><h4>{x.p.period} · {x.p.genre}</h4><p lang="zh">{x.quote}</p><p>{x.use}</p><p><a href={x.p.url} target="_blank" rel="noreferrer">{x.p.work}</a> · {x.p.locator}</p></article>)}{relatedExamples.length>0&&<p>Contextual readings from source excerpts; overlapping excerpts are not independent attestations.</p>}</>}
 {tab==='source'&&<><p>Public and private editions are kept separate; differing glosses are alternatives, not a merged definition.</p>{exact.some(x=>x.e.id.startsWith('private-'))&&exact.some(x=>!x.e.id.startsWith('private-'))&&<p><strong>Source alternatives / possible disagreement:</strong> compare the separately attributed entries; wording alone does not establish contradiction. Save a preference for this occurrence below.</p>}{results.slice(0,20).map(({e})=><p key={e.id}>{e.term} — {e.source}{e.locator?' · '+e.locator:''}</p>)}</>}
 </div><LookupStudyActions packId={packId} source={source} range={range} documentId={documentId} entries={entries} data={data} persist={persist} results={results}/></section>;
};

const GrammarSpanLine=({source,match})=>{let cursor=0;const nodes=[];for(const p of match.spans){if(p.start>cursor)nodes.push(<span key={'gap'+cursor}>{source.slice(cursor,p.start)}</span>);nodes.push(match.use.id==='use-cause-pair'&&(p.label==='Reason'||p.label==='Result')?<span key={p.start} title={p.label}>{p.text}</span>:<mark key={p.start} style={{background:'#78350f',color:'#fde68a',borderBottom:'2px solid #d97706'}} title={p.label}>{p.text}</mark>);cursor=p.end;}nodes.push(<span key="tail">{source.slice(cursor)}</span>);return <div><p lang="zh" style={{lineHeight:2,fontSize:20}}>{nodes}</p><div style={{display:'flex',gap:6,flexWrap:'wrap'}}>{match.spans.map(p=><span key={p.start} style={{fontSize:13,border:'1px solid #78350f',padding:'2px 5px'}}><strong>{p.text}</strong> · {p.label}</span>)}</div></div>;};
const GrammarIndex=({packId})=>{const ref=useReferenceEntries(packId),[q,setQ]=useState('');const modern=packId==='modern-mandarin-reference',uses=modern?GRAMMAR_USES.filter(u=>lookupNormalize([u.name,u.goal,u.meaning].join(' ')).includes(lookupNormalize(q))):[];return <section style={classicalCard}><h2>Grammar Index</h2><p>{modern?'10 contextual uses in the first slice. Other installed grammar entries are listed below.':'Classical Chinese · separate historical reference entries.'}</p><label>Search by purpose or grammar name<input aria-label="Grammar index search" style={classicalField} value={q} onChange={e=>setQ(e.target.value)}/></label>{!ref.installed?<p>Install the language pack to browse its grammar.</p>:<>{uses.map(u=><details key={u.id}><summary>{u.goal} — {u.name}</summary><p>{u.meaning}</p><p>{u.example} — {u.translation} (constructed)</p><p>Contrast: {u.contrast}</p><small>{u.source}</small></details>)}<details><summary>All installed grammar entries</summary>{ref.entries.filter(e=>e.kind==='grammar'&&lookupRank(e,q)).map(e=><article key={e.id}><h4>{e.term} · {e.reading}</h4><p>{e.meaning}</p><p>{e.example} — {e.translation}</p><small>{e.source}</small></article>)}</details></>}</section>;};

/* Local-only pilot judgments. No feedback is sent or used to tune public evidence. */
const RANKER_FEEDBACK_KEY='contextual-ranker-test-feedback-v1';
const readRankerFeedback=()=>{try{const raw=localStorage.getItem(RANKER_FEEDBACK_KEY);if(!raw)return {schema:1,records:{}};const v=JSON.parse(raw);if(v.schema!==1||!v.records||typeof v.records!=='object'||Array.isArray(v.records))throw Error('Invalid feedback store');return v;}catch{return null;}};
const rankerOccurrence=(packId,documentId,source,range,revision)=>JSON.stringify([packId,revision,documentId,cnSenseSuffix(source),source.length,range.start,range.end]);
const rankerExactRecord=(db,key,source)=>{const r=db?.records?.[key];return r?.source===source?r:null;};
let localRankWorker=null,rankerMessage=0;
const rankerWorker=()=>{if(!localRankWorker){localRankWorker=new Worker(new URL('./context-worker.js',offlineScope()));const invalidate=()=>localRankWorker?.postMessage({kind:'invalidate'});window.addEventListener('athenaeum-pack-change',invalidate);window.addEventListener('focus',invalidate);try{const c=new BroadcastChannel(PACK_DB);c.onmessage=invalidate;}catch{}}return localRankWorker;};
const useOfflineRanker=({packId,source,range,whole,ref,enabled,cold,adjacent})=>{
 const [reply,setReply]=useState(null);
 const key=range?JSON.stringify([packId,source,range.start,range.end,!!whole,adjacent]):'';
 useEffect(()=>{if(!enabled||cold||!range||!ref.installed||ref.loading||!['modern-mandarin-reference','classical-chinese-reference'].includes(packId))return;
  let active=true,w,id=++rankerMessage;const receive=e=>{if(active&&e.data?.id===id)setReply({key,entries:ref.entries,...e.data});};
  const fail=()=>{if(active)setReply({key,entries:ref.entries,error:'Local ranker unavailable; ordinary lookup retained.'});};
  try{w=rankerWorker();w.addEventListener('message',receive);w.addEventListener('error',fail);w.postMessage({kind:'rank',id,packId,source,range,whole,adjacent});}catch{fail();}
  const timer=setTimeout(()=>{if(active)setReply(prev=>prev?.key===key&&prev.entries===ref.entries&&prev.result?prev:{key,entries:ref.entries,error:'Local analysis is taking longer than expected; ordinary lookup remains available.'});},12000);
  return()=>{active=false;clearTimeout(timer);w?.removeEventListener('message',receive);w?.removeEventListener('error',fail);};
 },[key,ref.entries,ref.loading,ref.installed,enabled,cold]);
 return enabled&&!cold&&!ref.loading&&ref.installed&&reply?.key===key&&reply.entries===ref.entries?reply:null;
};
const rankerLatest=(record,kind,target)=>{const list=record?.judgments?.[kind]||[];return (target?list.filter(j=>j.target===target||j.status==='missing'):list).at(-1)||null;};
const RankerFeedback=({packId,documentId,source,range,reply,onRange,onChange,match,entry,grammar,enabled})=>{
 const [db,setDb]=useState(readRankerFeedback),[kind,setKind]=useState('sense'),[target,setTarget]=useState(''),[replacement,setReplacement]=useState(''),[note,setNote]=useState(''),[status,setStatus]=useState('');
 const result=reply?.result,revision=reply?.revision,key=revision&&range?rankerOccurrence(packId,documentId,source,range,revision):'',record=rankerExactRecord(db,key,source);
 const senseOptions=(result?.senses||[]).map(e=>({id:e.id,label:e.term+' · '+e.reading+' — '+e.meaning}));
 const grammarOptions=(result?.grammarUses||[]).map(u=>({id:u.id,label:u.name}));
 const boundaryOptions=range?[{id:range.start+':'+range.end,label:range.text},...(result?.boundaries||[]).map(b=>({id:b.start+':'+b.end,label:b.text+' (suggested expansion)'}))]:[];
 const clueOptions=[...(result?.top?.evidence||[]),...(match?.spans||[])].map(b=>({id:b.start+':'+b.end,label:b.text+' · '+b.label}));
 const options=kind==='sense'?senseOptions:kind==='grammar'?grammarOptions:kind==='boundary'?boundaryOptions:clueOptions;
 const defaultTarget=kind==='sense'?(result?.top?.id||entry?.id||senseOptions[0]?.id||''):kind==='grammar'?(match?.use.id||''):kind==='boundary'?range?.start+':'+range?.end:clueOptions[0]?.id||'';
 useEffect(()=>{setKind(grammar?'grammar':'sense');setTarget('');setReplacement('');setNote('');setStatus('');},[key,grammar]);
 const write=(next)=>{try{const current=readRankerFeedback();if(!current||JSON.stringify(current)!==JSON.stringify(db))throw Error('Feedback changed in another tab. Reopen lookup to refresh.');localStorage.setItem(RANKER_FEEDBACK_KEY,JSON.stringify(next));setDb(next);onChange(next);return true;}catch(e){setStatus(e.message||'Feedback could not be saved.');return false;}};
 const refresh=()=>{const v=readRankerFeedback();setDb(v);onChange(v);};
 useEffect(()=>{const fn=e=>{if(e.key===RANKER_FEEDBACK_KEY||e.key===null)refresh();};window.addEventListener('storage',fn);return()=>window.removeEventListener('storage',fn);},[]);
 const actual=target||defaultTarget;
 const chooseSpan=value=>{const parts=value.split(':').map(Number);return parts.length===2&&parts.every(Number.isInteger)&&parts[0]>=0&&parts[1]<=source.length&&parts[1]>parts[0]?parts:null;};
 const save=(action)=>{
  if(!db||!key||!result)return;
  if(action!=='missing'&&!actual&&kind!=='clue'){setStatus('Choose the individual result first.');return;}
  if((action==='corrected'||action==='multiple')&&!replacement){setStatus('Choose a replacement or second valid reading.');return;}
  if(action==='multiple'&&!['sense','grammar'].includes(kind)){setStatus('Multiple readings apply to sense or grammar.');return;}
  if(action==='multiple'&&replacement===actual){setStatus('Choose a different second reading.');return;}
  if(action==='corrected'&&['boundary','clue'].includes(kind)&&!chooseSpan(replacement)){setStatus('Select a valid exact span.');return;}
  const old=record||{packId,documentId,source,revision,start:range.start,end:range.end,term:range.text,judgments:{}};
  const item={kind,status:action,target:actual||'',replacement:action==='corrected'||action==='multiple'?replacement:'',comment:note.trim().slice(0,500),at:new Date().toISOString()};
  const prev=rankerLatest(old,kind,actual);
  if(prev&&['status','target','replacement','comment'].every(k=>prev[k]===item[k])){setStatus('Already recorded for this occurrence.');return;}
  const next={...db,records:{...db.records,[key]:{...old,judgments:{...old.judgments,[kind]:[...(old.judgments[kind]||[]),item].slice(-50)}}}};
  if(write(next)){setStatus(action==='missing'?'Missing entry recorded; no alternative promoted.':'Feedback saved locally.');setReplacement('');}
 };
 const undo=()=>{if(!db||!record)return;const choices=Object.entries(record.judgments).filter(([,v])=>v.length).sort((a,b)=>b[1].at(-1).at.localeCompare(a[1].at(-1).at));if(!choices.length)return;const [k,list]=choices[0];const next={...db,records:{...db.records,[key]:{...record,judgments:{...record.judgments,[k]:list.slice(0,-1)}}}};if(write(next))setStatus('Last feedback undone.');};
 const reset=()=>{if(!db||!window.confirm('Reset feedback for this language pack only? Study records and dictionaries are unchanged.'))return;const next={...db,records:Object.fromEntries(Object.entries(db.records).filter(([,r])=>r.packId!==packId))};if(write(next))setStatus('Language feedback reset.');};
 const exportPrivate=()=>{if(!db)return;const records=Object.values(db.records).filter(r=>r.packId===packId).map(r=>({packId:r.packId,revision:r.revision,start:r.start,end:r.end,judgments:Object.fromEntries(Object.entries(r.judgments).map(([k,v])=>[k,v.map(j=>({kind:j.kind,status:j.status,target:j.target,replacement:j.replacement,at:j.at}))]))}));classicalDownload(JSON.stringify({schema:1,passageTextIncluded:false,records},null,2),'athenaeum-private-feedback-metadata.json');};
 if(!enabled||!range)return null;
 return <section aria-label="Private reader feedback" style={{borderTop:'1px solid #57534e',marginTop:10,paddingTop:8}}><h4>Right / Wrong</h4><p style={{fontSize:13}}>Private, exact-occurrence feedback. Broader adaptation is off.</p>
 {!db?<p role="alert">Feedback store unavailable or damaged; existing bytes retained.</p>:!key?<p>Context analysis is not available yet. Full lookup remains usable.</p>:<>
 <label>Feedback layer<select aria-label="Feedback layer" style={classicalField} value={kind} onChange={e=>{setKind(e.target.value);setTarget('');setReplacement('');}}><option value="sense">Word sense</option><option value="grammar">Grammar reading</option><option value="boundary">Word boundary</option><option value="clue">Supporting clue</option></select></label>
 <label>Individual result<select aria-label="Feedback result" style={classicalField} value={actual} onChange={e=>setTarget(e.target.value)}><option value="">Choose result</option>{options.map(o=><option key={o.id} value={o.id}>{o.label}</option>)}</select></label>
 <div style={{display:'flex',gap:6,flexWrap:'wrap'}}><ClassicalButton disabled={!actual} onClick={()=>save('right')}>Right</ClassicalButton><ClassicalButton disabled={!actual} onClick={()=>save('wrong')}>Wrong</ClassicalButton><ClassicalButton onClick={()=>save('missing')}>Flag missing entry</ClassicalButton></div>
 <details><summary>Correct this result</summary><label>Replacement<select aria-label="Feedback replacement" style={classicalField} value={replacement} onChange={e=>setReplacement(e.target.value)}><option value="">No replacement</option>{options.map(o=><option key={o.id} value={o.id}>{o.label}</option>)}</select></label>
 {['boundary','clue'].includes(kind)&&<label>Exact text to correct to (unique occurrence)<input aria-label="Exact correction text" style={classicalField} onChange={e=>{const t=e.target.value,at=t?source.indexOf(t):-1;setReplacement(at>=0&&source.indexOf(t,at+1)<0?at+':'+(at+t.length):'');}}/></label>}
 <label>Private comment<textarea aria-label="Feedback comment" style={classicalField} value={note} onChange={e=>setNote(e.target.value)}/></label><div style={{display:'flex',gap:6,flexWrap:'wrap'}}><ClassicalButton disabled={!replacement} onClick={()=>save('corrected')}>Save correction</ClassicalButton>{['sense','grammar'].includes(kind)&&<ClassicalButton disabled={!replacement} onClick={()=>save('multiple')}>Both readings valid</ClassicalButton>}</div></details>
 {Object.entries(record?.judgments||{}).filter(([,v])=>v.length).map(([k,v])=>{const j=v.at(-1);return <p key={k}><strong>Your correction</strong> · {k}: {j.status}{j.replacement?' · '+(k==='boundary'||k==='clue'?(()=>{const r=chooseSpan(j.replacement);return r?source.slice(...r):'Unmatched span';})():j.replacement):''}{k==='boundary'&&j.status==='corrected'&&chooseSpan(j.replacement)&&<ClassicalButton onClick={()=>{const [a,b]=chooseSpan(j.replacement);onRange?.(lookupRange(source,a,b));}}>Use corrected boundary</ClassicalButton>}</p>;})}
 <div style={{display:'flex',gap:6,flexWrap:'wrap'}}><ClassicalButton disabled={!record||!Object.values(record.judgments).some(v=>v.length)} onClick={undo}>Undo feedback</ClassicalButton><ClassicalButton onClick={reset}>Reset language feedback</ClassicalButton><ClassicalButton onClick={exportPrivate}>Export feedback metadata</ClassicalButton></div><p style={{fontSize:12}}>Export excludes passage text, document title, comments and source fingerprints. Corrections from a different text or pack revision are retained but not reapplied automatically.</p></>}
 {status&&<p role="status">{status}</p>}</section>;
};

const SharedLookupCard=props=>{
 const {packId,source,range,onRange,documentId='',cold=false,data,persist,contextGlosses=[],onClose,initialGrammar=false,adjacent}=props;
 const ref=useReferenceEntries(packId),store=useLookupArchive(data,persist),ctx=React.useContext(OfflineStudyContext);
 const [grading,setGrading]=useState(false);
 const [fullDictionary,setFullDictionary]=useState(false);
 const [rankMode,setRankMode]=useState(()=>{try{return localStorage.getItem('contextual-ranker-test-mode:'+packId)==='experimental'?'experimental':'baseline';}catch{return 'baseline';}}),[feedbackOpen,setFeedbackOpen]=useState(false),[feedbackDb,setFeedbackDb]=useState(readRankerFeedback);
 const [grammar,setGrammar]=useState(initialGrammar),[more,setMore]=useState(false),[advanced,setAdvanced]=useState(false),[active,setActive]=useState(0),[status,setStatus]=useState(''),[practice,setPractice]=useState(null),[attempt,setAttempt]=useState(''),[revealed,setRevealed]=useState(false);
 useEffect(()=>{setGrammar(initialGrammar);setSentenceMode(false);setActive(0);setStatus('');setPractice(null);setAttempt('');setRevealed(false);if(!range){setMore(false);setAdvanced(false);}},[range?.start,range?.end,documentId,initialGrammar]);
 useEffect(()=>{const key=e=>{if(e.key==='Escape'&&!e.isComposing){e.stopPropagation();onClose?.();}};window.addEventListener('keydown',key);return()=>window.removeEventListener('keydown',key);},[onClose]);
 const modern=packId==='modern-mandarin-reference',phrase=range?.text||'';
 const [sentenceMode,setSentenceMode]=useState(false);
 const whole=!!range&&(sentenceMode||range.start===0&&range.end===source.length);
 const baselineCandidates=useMemo(()=>modern&&ref.installed&&range?grammarMatches(source,range,whole):[],[modern,ref.installed,source,range?.start,range?.end,whole]);
 const experimental=rankMode==='experimental';
 const reply=useOfflineRanker({packId,source,range,whole,ref,enabled:experimental,cold,adjacent});
 const rank=reply?.result;
 const candidates=experimental&&rank?rank.grammar:baselineCandidates;
 const feedbackKey=reply?.revision&&range?rankerOccurrence(packId,documentId,source,range,reply.revision):'';
 const personal=experimental?rankerExactRecord(feedbackDb,feedbackKey,source):null;
 const senseJudgment=rankerLatest(personal,'sense',rank?.top?.id||rank?.senses?.[0]?.id),clueJudgment=rankerLatest(personal,'clue');
 const ranked=useMemo(()=>phrase?ref.entries.filter(e=>e.kind==='dictionary').map(e=>({e,m:lookupRank(e,phrase)})).filter(x=>x.m).sort((a,b)=>a.m.rank-b.m.rank):[],[ref.entries,phrase]);
 const cue=lookupContextCue(packId,source,range);
 const rawMatch=candidates[active]||candidates[0],grammarJudgment=rankerLatest(personal,'grammar',rawMatch?.use.id),grammarRejected=experimental&&grammarJudgment&&['wrong','missing','corrected','multiple'].includes(grammarJudgment.status)&&(!rawMatch||grammarJudgment.target===rawMatch.use.id||grammarJudgment.status==='missing');
 const match=grammarRejected?null:rawMatch,ambiguous=match?.confidence.startsWith('Ambiguous');
 const preferred=ranked.find(x=>x.e.id===cue?.id)||ranked[0],entry=preferred?.e;
 const senseRejected=experimental&&senseJudgment&&['wrong','missing','corrected','multiple'].includes(senseJudgment.status)&&(!rank?.top||senseJudgment.target===rank.top.id||senseJudgment.status==='missing');
 const supportedSense=experimental&&!senseRejected?rank?.top:null;
 const personalSense=senseJudgment?.status==='corrected'?ref.entries.find(e=>e.id===senseJudgment.replacement):null;
 const personalGrammar=grammarJudgment?.status==='corrected'?(rank?.grammarUses||[]).find(u=>u.id===grammarJudgment.replacement):null;
 const clue=range?source.slice(Math.max(0,range.start-10),Math.min(source.length,range.end+10)):'';
 const canSave=!!range&&!store.error&&(!data||ctx?.saved);
 const save=()=>{if(!canSave)return;const state=store.state,key=lookupOccurrenceKey(packId,documentId,source,range),prev=state.notes[key];if(store.write({...state,notes:{...state.notes,[key]:{packId,documentId,start:range.start,end:range.end,quote:phrase,context:clue,note:prev?.note||'',preferred:match&&!ambiguous?match.use.id:prev?.preferred||entry?.id||'',sourceFingerprint:cnSenseSuffix(source)}}}))setStatus('Example saved.');};
 const queue=()=>{if(!canSave||!match||ambiguous||grammarRejected)return;const c=LOOKUP_CONTRASTS.find(c=>c.id===match.use.id);if(!c||!lookupContrastAvailable(c,ref.entries))return;const state=store.state,k=lookupContrastKey(c);if(!state.contrasts[k]&&!store.write({...state,contrasts:{...state.contrasts,[k]:{packId,contrastId:c.id,documentId,quote:phrase,context:clue,dueAt:Date.now(),history:[]}}}))return;setPractice(c);setAttempt('');setRevealed(false);setStatus('Pattern queued for review.');};
 const gradeInline=async rating=>{if(grading||!canSave||!practice||!revealed||!attempt.trim())return;const key=lookupContrastKey(practice),record=store.state.contrasts[key];if(!record||record.dueAt>Date.now())return;setGrading(true);try{const d=PACK_CATALOG.find(p=>p.id===packId),fresh=await packRead(d);if(!fresh||!lookupContrastAvailable(practice,fresh.data.entries)){setStatus('Review paused — pack unavailable.');return;}const now=Date.now(),dueAt=now+(rating==='again'?1:7)*86400000,state=store.state;if(store.write({...state,contrasts:{...state.contrasts,[key]:{...record,dueAt,history:[...record.history,{at:new Date(now).toISOString(),rating,attempt,dueAt}]}}})){setPractice(null);setRevealed(false);setStatus('Review recorded.');}}catch{setStatus('Review paused — pack cannot be verified.');}finally{setGrading(false);}};
 if(cold||!range)return null;
 return <section className={modern?"contextual-reader-card":"contextual-reader-card classical-contextual-sheet"} style={{...classicalCard,padding:12,marginTop:8}} aria-label="Contextual reader lookup" data-lookup-document={documentId} data-lookup-start={range.start} data-lookup-end={range.end}><div style={{display:'flex',justifyContent:'space-between',gap:8,alignItems:'center'}}><h3 style={{margin:0}}>{grammar?'What this does here':'Meaning here'}</h3>{onClose&&<ClassicalButton onClick={onClose}>Close lookup card</ClassicalButton>}</div><p lang="zh" style={{fontSize:22,color:'#fde68a',margin:'8px 0'}}>{phrase}</p>{<label style={{fontSize:13}}>Preview ranker<select aria-label="Preview ranker" style={classicalField} value={rankMode} onChange={e=>{setRankMode(e.target.value);try{localStorage.setItem('contextual-ranker-test-mode:'+packId,e.target.value);}catch{}setActive(0);setPractice(null);}}><option value="baseline">Baseline — working lookup</option><option value="experimental">Experimental — offline evidence</option></select></label>}{experimental&&<p role="status" style={{fontSize:13}}>{reply?.error||(!rank?'Analysing locally; ordinary lookup is available.':'Offline analysis ready · '+reply.ms.toFixed(1)+' ms · adaptation off')}</p>}
 {experimental&&rank?.unresolvedActor&&grammar&&<p><strong>Actor unresolved:</strong> No explicit actor is supplied by this fragment; no individual is asserted.</p>}{ref.loading&&!contextGlosses.length?<p role="status">Loading reference data…</p>:!ref.installed&&!contextGlosses.length?<p>Reference pack unavailable. Open Manage packs to install it.</p>:<>{experimental&&grammarRejected&&(grammar||phrase==='了'||phrase==='再')?<><p><strong>Your correction</strong> · {personalGrammar?personalGrammar.name:grammarJudgment.status==='multiple'?'Both readings marked valid: '+[grammarJudgment.target,grammarJudgment.replacement].map(id=>(rank?.grammarUses||[]).find(u=>u.id===id)?.name||id).join(' / '):'Grammar reading rejected; no alternative promoted.'}</p>{personalGrammar&&<p>{personalGrammar.meaning}</p>}</>:ambiguous?<><p><strong>Ambiguous — context needed.</strong> A verb-final 了 can mark a bounded event or a newly relevant situation. This line alone does not decide.</p><GrammarSpanLine source={source} match={match}/></>:match&&(grammar||phrase==='了'||phrase==='再')?<><p><strong>{match.use.name}</strong> · {match.confidence}</p><p>{match.use.meaning}</p><p style={{color:'#d6d3d1'}}><strong>Context clue:</strong> {experimental&&['wrong','corrected','missing'].includes(clueJudgment?.status)?'Rejected or corrected by you; original clue not treated as verified.':match.use.clue}</p><GrammarSpanLine source={source} match={match}/><p>{match.use.example} — {match.use.translation} <small>{modern?'(constructed)':'(source excerpt; editorial translation)'}</small></p>{experimental&&whole&&candidates.length>1&&<div><h4>Other constructions in this sentence</h4>{candidates.filter(m=>m!==match).map((m,i)=><article key={m.use.id+':'+i}><p><strong>{m.use.name}</strong> · {m.confidence.startsWith('Ambiguous')?'Competing interpretation; unresolved':'Compatible construction (separate occurrence or role)'}</p><GrammarSpanLine source={source} match={m}/></article>)}</div>}</>:grammar?<><p>No reliable contextual grammar match for this selection. The grammar index and dictionary remain available; a marker alone is not a parse.</p>{!modern&&contextGlosses[0]&&<p>{contextGlosses[0].meaning}</p>}</>:<>{experimental?<>{!modern&&contextGlosses[0]&&<p><strong>Curated historical gloss:</strong> {contextGlosses[0].meaning}</p>}{personalSense?<p><strong>Your correction:</strong> {personalSense.meaning}</p>:senseRejected?<p><strong>Your correction:</strong> {senseJudgment.status==='multiple'?'Both readings marked valid: '+[senseJudgment.target,senseJudgment.replacement].map(id=>ref.entries.find(e=>e.id===id)?.meaning||id).join(' / '):'Result rejected or missing; no alternative promoted.'}</p>:supportedSense?<p><strong>Supported interpretation:</strong> {supportedSense.meaning}</p>:<p><strong>{rank?.status==='missing'?'Missing exact entry':rank?.status==='alternatives'||rank?.status==='ambiguous'?'Several interpretations remain possible':'Ordinary dictionary lookup'}</strong> · No contextual reading asserted.</p>}{supportedSense&&!['wrong','corrected','missing'].includes(clueJudgment?.status)&&<p><strong>Context clue:</strong> {supportedSense.evidence.map(e=>(e.segment?e.segment+' sentence: ':'')+e.text).join(' · ')}</p>}{!supportedSense&&(rank?.senses?.length?rank.senses.slice(0,3):ranked.slice(0,3).map(x=>x.e)).map(e=><p key={e.id}>{e.term} · {e.reading} — {e.meaning}</p>)}{rank?.boundaries?.length>0&&<details><summary>Possible word boundaries</summary><p>Selection stays fixed unless you choose an expansion.</p>{rank.boundaries.slice(0,8).map(b=><ClassicalButton key={b.start+':'+b.end} onClick={()=>onRange?.(lookupRange(source,b.start,b.end))}>{b.text}</ClassicalButton>)}</details>}</>:<p>{contextGlosses[0]?.meaning||entry?.meaning||'No matching installed sense.'}</p>}{!experimental&&<><p style={{color:'#d6d3d1'}}><strong>Context clue:</strong> {cue?.why||contextGlosses[0]?.caution||(ranked.length>1?'Dictionary candidate; the context does not resolve all senses.':'Dictionary match, not a verified contextual interpretation.')}</p>{entry?.example&&<p>{entry.example} — {entry.translation} <small>(reference example)</small></p>}{!entry?.example&&<p>In this line: {clue}</p>}</>}</>}
 {experimental&&rank?.segmentation&&<details style={{marginTop:8}}><summary>Sentence word boundaries (experimental)</summary>{rank.segmentation.status!=='candidate-paths'?<p>Not analysed: {rank.segmentation.reason}. Ordinary lookup remains available.</p>:<><p>Candidate token paths, not verified parses. The selection and asserted meaning are unchanged. Unknown tokens are marked with ?.</p>{rank.segmentation.paths.map((path,i)=><div key={i} style={{margin:'8px 0',padding:'6px',border:'1px solid #57534e',borderRadius:4}}><small>{i===0?'Search preference':'Alternative '+i} · {path.selection==='exact'?'selection retained as one token':path.selection==='overlapping'?'overlapping word': 'selection split'} · {path.unknown} unknown · {path.compatible} boundary-aligned cues</small><div lang="zh" style={{display:'flex',flexWrap:'wrap',gap:4,marginTop:4}}>{path.tokens.map(t=><span key={t.start} style={{padding:'2px 4px',border:'1px solid #57534e',borderRadius:3,color:t.start<range.end&&t.end>range.start?'#fde68a':'#d6d3d1',overflowWrap:'anywhere'}}>{t.text}{t.kind==='unknown'?'?':''}</span>)}</div>{path.relations?.length>0&&<div style={{marginTop:6}}><small>Grammatical relationships (existing evidence)</small>{path.relations.map((g,j)=><div key={j} style={{marginTop:4}}><small>{g.status==='aligned'?'Boundary-aligned candidate':g.status==='boundary-conflict'?'Boundary conflict':g.status==='incomplete'?'Incomplete dictionary coverage':g.status==='ambiguous'?'Competing readings — unresolved':'Editorial inference — not explicitly written'}</small>{g.uses.map(u=><div key={u.id}><strong style={{fontSize:12}}>{u.name}</strong><div style={{fontSize:12,overflowWrap:'anywhere'}}>{u.roles.map(s=>s.label+': '+s.text).join(' · ')}</div></div>)}</div>)}</div>}{path.joint?.hypotheses?.some(h=>h.assignments.length>0)&&<div style={{marginTop:8}}><small>Joint sense hypotheses (not assertions)</small>{path.joint.hypotheses.filter(h=>h.assignments.length>0).map((h,k)=><div key={k} style={{marginTop:4,borderTop:'1px solid #57534e'}}><small>Hypothesis {k+1} · {h.unresolved} unresolved tokens</small>{h.assignments.map(a=><div key={a.start} style={{fontSize:12,overflowWrap:'anywhere'}}>{a.text} — {a.meaning||a.id} · {a.score===0?'pair-compatible only':a.clues.some(c=>c.kind==='grammar')?'grammatical evidence':'contextual evidence'}</div>)}{h.links.map(l=><div key={l.id+':'+l.left.start} style={{fontSize:12}}>{l.label} (compatibility, not independent proof)</div>)}</div>)}</div>}</div>)}</>}</details>}
 <div style={{display:'flex',gap:6,flexWrap:'wrap'}}><ClassicalButton onClick={()=>{setGrammar(v=>!v);setSentenceMode(!grammar);setActive(0);}}>{grammar?'Meaning here':'Explain this sentence'}</ClassicalButton><ClassicalButton disabled={!canSave} onClick={save}>Save this example</ClassicalButton>{match&&!ambiguous&&LOOKUP_CONTRASTS.some(c=>c.id===match.use.id&&c.packId===packId)&&<ClassicalButton disabled={!canSave} onClick={queue}>Practise this pattern</ClassicalButton>}</div>
 {practice&&<section style={{borderTop:'1px solid #57534e',marginTop:8}}><h4>Fresh contrast</h4><p>{practice.ex}</p><label>Your answer<textarea aria-label="Inline pattern answer" style={classicalField} value={attempt} onChange={e=>{setAttempt(e.target.value);setRevealed(false);}}/></label><ClassicalButton disabled={!attempt.trim()} onClick={()=>setRevealed(true)}>Reveal explanation</ClassicalButton>{revealed&&<><p>{practice.answer}</p><div style={{display:'flex',gap:6,flexWrap:'wrap'}}><ClassicalButton disabled={grading||!canSave||store.state.contrasts[lookupContrastKey(practice)]?.dueAt>Date.now()} onClick={()=>gradeInline('again')}>Review again</ClassicalButton><ClassicalButton disabled={grading||!canSave||store.state.contrasts[lookupContrastKey(practice)]?.dueAt>Date.now()} onClick={()=>gradeInline('good')}>Recall successful</ClassicalButton></div></>}</section>}
 </>}
 {experimental&&<div><ClassicalButton aria-expanded={fullDictionary} onClick={()=>setFullDictionary(v=>!v)}>Full dictionary lookup</ClassicalButton>{fullDictionary&&<LegacyLookupCard {...props}/>}</div>}{experimental&&<div><ClassicalButton aria-expanded={feedbackOpen} onClick={()=>setFeedbackOpen(v=>!v)}>Right / Wrong · feedback</ClassicalButton>{feedbackOpen&&<RankerFeedback packId={packId} documentId={documentId} source={source} range={range} reply={reply} onRange={onRange} onChange={setFeedbackDb} match={rawMatch} entry={entry} grammar={grammar} enabled={experimental}/>}</div>}
 <div><ClassicalButton aria-expanded={more} onClick={()=>setMore(v=>!v)}>More</ClassicalButton>{more&&<><div style={{display:'flex',gap:6,flexWrap:'wrap'}}>{candidates.map((m,i)=><ClassicalButton key={m.use.id+':'+i} onClick={()=>{setActive(i);setGrammar(true);setPractice(null);}}>{m.use.name}</ClassicalButton>)}</div>{match&&<><p>Contrast: {match.use.contrast}</p><p>Reference: {match.use.source}</p></>}{ranked.slice(0,8).map(({e,m})=><p key={e.id}><strong>{e.term} · {e.reading}</strong> — {e.meaning} <small>{m.label} · {e.source}</small></p>)}<div><ClassicalButton aria-expanded={advanced} onClick={()=>setAdvanced(v=>!v)}>Advanced reference and research tools</ClassicalButton>{advanced&&!fullDictionary&&<LegacyLookupCard {...props}/>}</div></>}</div>
 {status&&<p role="status">{status}</p>}{store.error&&<p role="alert">{store.error}</p>}</section>;
};

const ScholarText=({entry,active,onLookup,fontSize,punct=false,range})=>{
 const terms=[...new Set([...scholarGlosses(entry).map(g=>g.quote),...HIST_REF.filter(g=>g.doc===entry.id).map(g=>g.term),active].filter(Boolean))].filter(t=>entry.text.includes(t)).sort((a,b)=>b.length-a.length);
 const display=punct&&entry.punctuation?entry.punctuation:entry.text;
 const aligned=lookupAlign(entry.text,display),units=aligned||lookupAlign(entry.text,entry.text);
 const spans=[];let i=0;
 while(i<units.length){const u=units[i];if(!u.source){spans.push({text:u.char,interactive:false,key:u.start});i++;continue;}const t=terms.find(t=>entry.text.startsWith(t,u.source.start))||u.char;const end=u.source.start+t.length;let shown='',j=i;while(j<units.length&&(j===i||!units[j].source||units[j].source.start<end)){shown+=units[j].char;j++;}spans.push({text:shown,range:lookupRange(entry.text,u.source.start,end),interactive:true,key:u.start});i=j;}
 return <><div lang="zh-Hant" className="font-cn" style={{...classicalText,fontSize}}>{spans.map(x=>x.interactive?<button type="button" key={x.key} aria-label={'Look up '+x.range.text+' at '+x.range.start} aria-pressed={!!range&&x.range.start<range.end&&x.range.end>range.start} onClick={()=>onLookup(x.range.text,x.range)} style={{font:'inherit',color:range&&x.range.start<range.end&&x.range.end>range.start?'#fde68a':'#fda4af',background:range&&x.range.start<range.end&&x.range.end>range.start?'#78350f':'transparent',borderBottom:'1px dotted currentColor',padding:0,maxWidth:'100%',overflowWrap:'anywhere'}}>{x.text}</button>:<React.Fragment key={x.key}>{x.text}</React.Fragment>)}</div>{punct&&!aligned&&<p>Editorial text differs from the source; showing original for safe lookup.</p>}</>;
};
const ScholarReader=({data,persist,onNavigate,initialSelected=''})=>{
 const [selected,setSelected]=useState(SCHOLAR_DOCUMENTS.some(x=>x.id===initialSelected)?initialSelected:SCHOLAR_DOCUMENTS[0].id),[tab,setTab]=useState('lookup'),[lookup,setLookup]=useState(''),[search,setSearch]=useState(''),[quote,setQuote]=useState(''),[note,setNote]=useState(''),[punct,setPunct]=useState(false),[status,setStatus]=useState('');
 const p=SCHOLAR_DOCUMENTS.find(x=>x.id===selected);
 const [lookupSelection,setLookupSelection]=useState(null);const classicalLookupFocus=useRef(null);
 useEffect(()=>{const map=exposureMap(data);if(!map[selected])persist({readingExposure:{...map,[selected]:new Date().toISOString()}});},[selected]);
 const fontSize=({small:'clamp(19px,3vw,24px)',standard:classicalText.fontSize,large:'clamp(28px,5vw,40px)'})[readingPrefs(data).font]||classicalText.fontSize;
 const stored=scholarNotes(data),notes=stored[p.id]||[];
 const indexed=[...HIST_REF,...(termIndexState(data).terms||[])].filter(x=>x.doc===p.id);
 const glosses=scholarGlosses(p);
 const exact=lookup.trim(),offsets=termOccurrences(p.text,exact);
 const lookupGloss=glosses.filter(g=>exact&&(g.term.includes(exact)||g.quote.includes(exact)||exact.includes(g.term)||exact.includes(g.quote)));
 const lookupRef=indexed.filter(g=>exact&&(g.term.includes(exact)||exact.includes(g.term)));
 const concordance=search.trim()?scholarSearch(search.trim()):[];
 const alignments=researchState(data)[p.id]?.alignments||[];
 const readings=philoState(data).readings[p.id]||[];
 const personalRefs=philoState(data).references||[];
 const switchDoc=id=>{setSelected(id);setLookupSelection(null);setLookup('');setQuote('');setNote('');setPunct(false);setStatus('');};
 const selectLookup=(t,r=null)=>{if(!lookupSelection)classicalLookupFocus.current=document.activeElement;setLookup(t);const os=termOccurrences(p.text,t);setLookupSelection(r||(os.length===1?lookupRange(p.text,os[0],os[0]+t.length):null));setTab('lookup');};
 const addNote=()=>{const start=uniqueOffset(p.text,quote);if(start<0||!note.trim())return;const item={id:dossierNewId(),quote,start,end:start+quote.length,note:note.trim(),createdAt:new Date().toISOString()};persist({scholarNotes:{...stored,[p.id]:[...notes,item]}});setQuote('');setNote('');setStatus('Source-anchored reader note saved.');};
 const exportReader=()=>classicalDownload(['SCHOLARLY READING — '+p.title,researchCitation(p),'UNCHANGED TRANSCRIPTION',p.text,'EDITORIAL PUNCTUATION',p.punctuation||'','EDITORIAL GRAMMAR',p.grammar||p.feedback||'','EDITORIAL TRANSLATION',p.translation||'','PERSONAL READER NOTES',...notes.flatMap(n=>[n.quote+' | UTF-16 '+n.start+'–'+n.end,n.note]),'PERSONAL ALIGNED TRANSLATIONS AND ANNOTATIONS',...alignments.flatMap(a=>[a.base,a.translation,a.note]),'PERSONAL ALTERNATIVE READINGS',...readings.flatMap(r=>[r.text,r.interpretation])].join('\n'),'scholarly-reading-notes.txt');
 return <section style={classicalCard}><h2>Scholarly reader</h2><p>Research mode: editorial answers and contextual references are available without a learning attempt. Opening them may affect later cold-reading assessments. Existing study histories remain separate.</p>
 <label>Reader document<select aria-label="Reader document" style={classicalField} value={selected} onChange={e=>switchDoc(e.target.value)}>{SCHOLAR_DOCUMENTS.map(x=><option key={x.id} value={x.id}>{x.period} · {x.title}</option>)}</select></label>
 <div style={{display:'grid',gridTemplateColumns:'repeat(auto-fit,minmax(min(100%,320px),1fr))',gap:12}}>
 <article style={{...classicalCard,padding:12}}><h3>{p.title}</h3><p>{p.period} · {p.genre}</p><ClassicalLibrarySource entry={p}/><p>{p.context}</p>
 <label><input type="checkbox" checked={punct} onChange={e=>setPunct(e.target.checked)}/> Show editorial punctuation</label>
 <ScholarText entry={p} active={lookup} onLookup={selectLookup} fontSize={fontSize} punct={punct} range={lookupSelection}/>
 <OfflineStudyControl kind="scholar" id={p.id}/>
 <p style={{fontSize:13}}>Select an indexed phrase, or enter any exact character or phrase in the lookup panel. The punctuation view is editorial and does not alter the source.</p>
 <ClassicalButton onClick={()=>onNavigate(p.id==='cangue-reform'?'transfer':EXTENDED_CORPUS.some(x=>x.id===p.id)?'corpus':CLASSICAL_LIBRARY.some(x=>x.id===p.id)?'library':'main',p.id)}>Open learning workspace</ClassicalButton>
 </article>
 <aside style={{...classicalCard,padding:12}}><SharedLookupCard packId="classical-chinese-reference" source={p.text} range={lookupSelection} onRange={r=>selectLookup(r.text,r)} documentId={p.id} data={data} persist={persist} referentNote={p.grammar||''} contextGlosses={lookupSelection?glosses.filter(g=>g.quote===lookupSelection.text&&termOccurrences(p.text,g.quote).length===1):[]} onClose={()=>{setLookupSelection(null);setLookup('');const target=classicalLookupFocus.current;requestAnimationFrame(()=>{if(target?.isConnected)target.focus({preventScroll:true});});}}/><h3>Reading tools</h3><div style={{display:'flex',flexWrap:'wrap',gap:6}}>{[['lookup','Phrase lookup'],['grammar','Grammar and translation'],['notes','Reader annotations'],['search','Corpus concordance'],['references','Reference navigation']].map(([id,label])=><ClassicalButton key={id} aria-pressed={tab===id} onClick={()=>{setTab(id);setStatus('');}}>{label}</ClassicalButton>)}</div>
 {tab==='lookup'&&<><label>Exact phrase lookup<input aria-label="Exact phrase lookup" style={classicalField} value={lookup} onChange={e=>setLookup(e.target.value)}/></label>{exact&&<><p role="status">{offsets.length} exact occurrence{offsets.length===1?'':'s'} in this transcription</p>{(lookupSelection?.text===exact?[]:lookupGloss).map((g,i)=><article key={i}><h4>{g.term}</h4><p>{g.meaning}</p><p>{g.caution}</p></article>)}{lookupRef.map((g,i)=><article key={'ref'+i}><h4>{g.term} · {g.type}</h4><p>{g.meaning}</p><p>{g.scope}</p></article>)}{!lookupGloss.length&&!lookupRef.length&&<p>No curated contextual entry for this phrase. Exact occurrence counts are not dictionary definitions.</p>}<p><a href={'https://www.zdic.net/hans/'+encodeURIComponent(exact)} target="_blank" rel="noreferrer">Consult 漢典 for this query</a></p><ClassicalButton onClick={()=>{setSearch(exact);setTab('search');}}>Find across corpus</ClassicalButton></>}<h4>Indexed phrases in this passage</h4><div style={{display:'flex',gap:6,flexWrap:'wrap'}}>{glosses.map((g,i)=><ClassicalButton key={i} onClick={()=>selectLookup(g.quote)}>{g.term}</ClassicalButton>)}{indexed.map((g,i)=><ClassicalButton key={'r'+i} onClick={()=>selectLookup(g.term)}>{g.term}</ClassicalButton>)}</div></>}
 {tab==='grammar'&&<><h4>Editorial grammatical analysis</h4><p>{p.grammar||p.feedback||'No analysis available.'}</p>{p.clauses&&<details><summary>Clause analysis ({p.clauses.length})</summary>{p.clauses.map(([text,analysis],i)=><div key={i}><ClassicalChinese>{text}</ClassicalChinese><p>{analysis}</p></div>)}</details>}<h4>Editorial translation</h4><p>{p.translation}</p>{p.modern&&<><h4>Modern Mandarin paraphrase</h4><ClassicalChinese>{p.modern}</ClassicalChinese></>}</>}
 {tab==='notes'&&<><h4>Source-anchored reader notes</h4><label>Exact reader quotation<textarea aria-label="Exact reader quotation" style={classicalField} value={quote} onChange={e=>setQuote(e.target.value)}/></label>{quote&&uniqueOffset(p.text,quote)<0&&<p role="alert">Quotation must occur exactly once in the source.</p>}<label>Reader annotation<textarea aria-label="Reader annotation" style={classicalField} rows={3} value={note} onChange={e=>setNote(e.target.value)}/></label><ClassicalButton disabled={uniqueOffset(p.text,quote)<0||!note.trim()} onClick={addNote}>Save reader note</ClassicalButton>{notes.map(n=><article key={n.id}><ClassicalChinese>{n.quote}</ClassicalChinese><p>{n.note}</p><ClassicalButton onClick={()=>persist({scholarNotes:{...stored,[p.id]:notes.filter(x=>x.id!==n.id)}})}>Remove reader note</ClassicalButton></article>)}<h4>Existing research apparatus</h4>{alignments.length?alignments.map(a=><article key={a.id}><ClassicalChinese>{a.base}</ClassicalChinese><p>{a.translation}</p><p>{a.note}</p></article>):<p>No aligned research annotations for this document.</p>}<h4>Existing alternative readings</h4>{readings.length?readings.map(r=><article key={r.id}><ClassicalChinese>{r.text}</ClassicalChinese><p>{r.interpretation}</p></article>):<p>No alternative readings saved.</p>}</>}
 {tab==='search'&&<><h4>Exact cross-corpus concordance</h4><label>Corpus search phrase<input aria-label="Corpus search phrase" style={classicalField} value={search} onChange={e=>setSearch(e.target.value)}/></label><p role="status">{concordance.length} matching corpus documents · {concordance.reduce((n,x)=>n+x.offsets.length,0)} occurrences</p><p>Short and extended excerpts can overlap; these counts are not independent historical attestations. No automatic variant normalization is applied.</p>{concordance.map(({p:x,offsets:os})=><article key={x.id} style={{borderTop:'1px solid #44403c',padding:'8px 0'}}><h4>{x.title} · {x.period}</h4>{os.map(i=><p key={i} lang="zh-Hant">{x.text.slice(Math.max(0,i-10),i)}<strong style={{color:'#fda4af'}}>{search.trim()}</strong>{x.text.slice(i+search.trim().length,i+search.trim().length+10)}</p>)}<ClassicalButton onClick={()=>{switchDoc(x.id);setLookup(search.trim());setTab('lookup');}}>Read result: {x.title}</ClassicalButton></article>)}</>}
 {tab==='references'&&<><h4>Dictionary and reference-book routes</h4><p><a href="https://www.zdic.net/" target="_blank" rel="noreferrer">漢典 dictionary</a> · <a href="https://ctext.org/" target="_blank" rel="noreferrer">Chinese Text Project</a></p><p>Reference works are bibliographic guides; consult the relevant sections in your own copies. No private files or book contents are transmitted.</p>{REFERENCE_GUIDES.map(g=><details key={g.author+g.title}><summary>{g.author} — {g.title}</summary><p>{g.focus}</p></details>)}<h4>Personal bibliography</h4>{personalRefs.map(r=><article key={r.id}><strong>{r.title}</strong><p>{r.author} · {r.locator}</p>{philoSafeURL(r.url)&&<a href={philoSafeURL(r.url)} target="_blank" rel="noreferrer">Open personal reference</a>}</article>)}<ClassicalButton onClick={()=>onNavigate('references')}>Open reference study</ClassicalButton></>}
 {status&&<p role="status">{status}</p>}
 </aside></div><ClassicalButton onClick={exportReader}>Export scholarly reading (.txt)</ClassicalButton></section>;
};


/* v0.8.1 — complete Classical archive, versioned envelope, guarded replacement.
   No Mandarin, IndexedDB, Firebase configuration or other origin storage keys. */
const CLASSICAL_RECOVERY_KEY=CLASSICAL_KEY+'-pre-restore';
const CLASSICAL_ARCHIVE_FORMAT='athenaeum-classical-preview';
const archiveObject=v=>!!v&&typeof v==='object'&&!Array.isArray(v);
const archiveText=v=>typeof v==='string';
const archiveBool=v=>typeof v==='boolean';
const archiveNumber=v=>typeof v==='number'&&Number.isFinite(v);
const archiveStringArray=v=>Array.isArray(v)&&v.every(archiveText);
const archiveNumberArray=v=>Array.isArray(v)&&v.every(x=>Number.isInteger(x)&&x>=0);
const archiveShape=(v,fields)=>archiveObject(v)&&Object.entries(fields).every(([k,test])=>test(v[k]));
const archiveOptional=(v,fields)=>archiveObject(v)&&Object.entries(fields).every(([k,test])=>v[k]===undefined||test(v[k]));
const archiveList=test=>v=>Array.isArray(v)&&v.every(test);
const archiveMap=test=>v=>archiveObject(v)&&Object.values(v).every(test);
const archiveSafeTree=(v,depth=0)=>{
 if(depth>30)return false;
 if(v===null||archiveText(v)||archiveBool(v)||archiveNumber(v))return true;
 if(Array.isArray(v))return v.every(x=>archiveSafeTree(x,depth+1));
 return archiveObject(v)&&Object.keys(v).every(k=>!['__proto__','prototype','constructor'].includes(k)&&archiveSafeTree(v[k],depth+1));
};
const archiveURL=v=>archiveText(v)&&(!v||!!philoSafeURL(v));
const archiveReference=v=>archiveShape(v,{id:archiveText,title:archiveText,locator:archiveText,url:archiveURL})&&archiveOptional(v,{author:archiveText,year:archiveText,note:archiveText,kind:archiveText});
const archivePin=v=>archiveShape(v,{id:archiveText,passageId:archiveText,quote:archiveText,source:archiveText,locator:archiveText,url:archiveURL});
const archiveNote=v=>archiveShape(v,{id:archiveText,type:archiveText,text:archiveText,pinIds:archiveStringArray});
const archiveLinkedNotes=v=>v.notes.every(n=>n.pinIds.every(id=>v.pins.some(p=>p.id===id)));
const archiveReading=v=>archiveShape(v,{attempt:archiveText,submitted:archiveBool,hints:archiveNumberArray})&&archiveOptional(v,{seen:archiveNumberArray,assisted:archiveBool,rating:archiveText});
const archiveHistory=v=>archiveShape(v,{at:archiveText,rating:archiveText,attempt:archiveText,dueAt:archiveNumber})&&archiveOptional(v,{hintsSeen:archiveNumberArray,assisted:archiveBool,note:archiveText,firstExposure:archiveBool});
const archiveDrill=v=>archiveShape(v,{itemId:archiveText,skill:archiveText,choice:archiveNumber,correct:archiveBool,confidence:archiveText,firstEncounter:archiveBool,error:archiveText,at:archiveText,dueAt:archiveNumber})&&ADAPTIVE_ITEMS.some(q=>q.id===v.itemId&&q.skill===v.skill&&Number.isInteger(v.choice)&&v.choice>=0&&v.choice<q.choices.length&&v.correct===(v.choice===q.correct));
const archiveSession=v=>v===null||archiveShape(v,{kind:archiveText,day:archiveText,ids:archiveStringArray,index:archiveNumber,results:archiveList(archiveDrill),completedAt:archiveText})&&['diagnostic','daily','remediation'].includes(v.kind)&&v.ids.length>0&&v.ids.every(id=>ADAPTIVE_ITEMS.some(q=>q.id===id))&&Number.isInteger(v.index)&&v.index>=0&&v.index<v.ids.length&&v.results.length>=v.index&&v.results.length<=v.index+1&&v.results.every((h,i)=>h.itemId===v.ids[i]);
const archiveScholarNote=v=>archiveShape(v,{id:archiveText,quote:archiveText,start:archiveNumber,end:archiveNumber,note:archiveText});
const archivePrefs=v=>archiveObject(v)&&archiveOptional(v,{compact:archiveBool,font:x=>['small','standard','large'].includes(x)});
const archiveValidate=data=>{
 if(!archiveSafeTree(data)||!archiveShape(data,{version:v=>v===1,attempt:archiveText,submitted:archiveBool,hints:archiveNumberArray}))throw Error('Invalid or unsupported Classical archive schema.');
 if(data.saved!==null&&data.saved!==undefined&&!archiveShape(data.saved,{attempt:archiveText,feedback:archiveBool,note:archiveText}))throw Error('Invalid guided review record.');
 if(data.custom!==null&&data.custom!==undefined&&(!archiveReading(data.custom)||!archiveShape(data.custom,{title:archiveText,source:archiveText,text:archiveText,hint1:archiveText,hint2:archiveText})))throw Error('Invalid custom passage record.');
 const checks={
  revision:archiveText,
  notebook:archiveMap(v=>archiveShape(v,{note:archiveText})&&archiveOptional(v,{practice:p=>archiveShape(p,{attempt:archiveText,revealed:archiveBool,revision:archiveText})})),
  libraryStudy:archiveMap(v=>archiveShape(v,{round:archiveReading,history:archiveList(h=>archiveHistory(h)&&archiveNumberArray(h.hintsSeen))})&&archiveOptional(v,{dueAt:archiveNumber})),
  dossierStudy:archiveMap(v=>archiveShape(v,{pins:archiveList(archivePin),notes:archiveList(archiveNote),annotations:archiveMap(archiveText),recall:r=>archiveShape(r,{attempt:archiveText,submitted:archiveBool,feedback:archiveBool,familiar:archiveBool,reflection:archiveText})})&&archiveLinkedNotes(v)),
  philology:v=>archiveShape(v,{readings:archiveMap(archiveList(r=>archiveShape(r,{id:archiveText,text:archiveText,interpretation:archiveText}))),references:archiveList(archiveReference)}),
  personalDossiers:archiveList(v=>archiveShape(v,{id:archiveText,title:archiveText,question:archiveText,passages:archiveList(p=>archiveShape(p,{id:archiveText,title:archiveText,source:archiveText,locator:archiveText,url:archiveURL,text:archiveText,context:archiveText})),pins:archiveList(archivePin),notes:archiveList(archiveNote),references:archiveList(archiveReference)})&&archiveLinkedNotes(v)&&v.pins.every(p=>v.passages.some(t=>t.id===p.passageId&&t.text.includes(p.quote)))),
  curriculum:archiveMap(v=>archiveOptional(v,{attempt:archiveText,submitted:archiveBool,hint:archiveBool,hintSeen:archiveBool,feedback:archiveBool,transfer:archiveText,transferSubmitted:archiveBool,transferFeedback:archiveBool,reflection:archiveText,rating:archiveText,completedAt:archiveText})),
  adaptive:v=>archiveShape(v,{history:archiveList(archiveDrill),session:archiveSession,diagnosticDone:archiveBool,lastDaily:archiveText}),
  extendedCorpus:archiveMap(v=>archiveReading(v)&&archiveShape(v,{vocab:archiveStringArray,seen:archiveNumberArray,revision:archiveText,rating:archiveText})&&archiveOptional(v,{familiar:archiveBool,clauseNotes:archiveMap(n=>archiveShape(n,{attempt:archiveText,revealed:archiveBool}))})),
  historicalVocabReviews:archiveMap(v=>archiveShape(v,{dueAt:archiveNumber,history:archiveList(archiveHistory)})),
  researchApparatus:archiveMap(v=>archiveShape(v,{witnesses:archiveList(w=>archiveShape(w,{id:archiveText,title:archiveText,locator:archiveText,url:archiveURL,text:archiveText})),alignments:archiveList(a=>archiveShape(a,{id:archiveText,base:archiveText,witnessId:archiveText,variant:archiveText,translation:archiveText,note:archiveText,kind:archiveText,baseStart:archiveNumber,baseEnd:archiveNumber}))})&&v.alignments.every(a=>!a.witnessId||v.witnesses.some(w=>w.id===a.witnessId&&w.text.includes(a.variant)))),
  historicalReference:v=>archiveShape(v,{terms:archiveList(t=>archiveShape(t,{id:archiveText,doc:archiveText,term:archiveText,type:archiveText,meaning:archiveText}))}),
  scholarNotes:archiveMap(archiveList(archiveScholarNote)),
  readingExposure:archiveMap(archiveText),
  offlineStudyPins: v=>archiveList(p=>archiveShape(p,{kind:k=>['guided','custom','library','schedule','corpus','dossier','personal','scholar'].includes(k),id:archiveText})&&!!p.id)(v)&&new Set(v.map(p=>p.kind+':'+p.id)).size===v.length,
  lookupStudy:v=>archiveShape(v,{notes:archiveMap(n=>archiveShape(n,{packId:archiveText,documentId:archiveText,start:archiveNumber,end:archiveNumber,quote:archiveText,context:archiveText,note:archiveText,preferred:archiveText,sourceFingerprint:archiveText})&&Number.isInteger(n.start)&&Number.isInteger(n.end)&&n.start>=0&&n.end-n.start===n.quote.length),gaps:archiveList(g=>archiveShape(g,{id:archiveText,packId:archiveText,documentId:archiveText,quote:archiveText,context:archiveText,comment:archiveText,at:archiveText})),contrasts:archiveMap(c=>archiveShape(c,{packId:archiveText,contrastId:archiveText,documentId:archiveText,quote:archiveText,context:archiveText,dueAt:archiveNumber,history:archiveList(archiveHistory)}))}),
  packStudy:archiveMap(v=>archiveShape(v,{packId:archiveText,entryId:archiveText,label:archiveText,note:archiveText,example:archiveText,queued:archiveBool,dueAt:archiveNumber,history:archiveList(h=>archiveShape(h,{at:archiveText,rating:r=>['again','good'].includes(r),dueAt:archiveNumber}))})),
  readingPreferences:archivePrefs
 };
 for(const [k,test] of Object.entries(checks))if(data[k]!==undefined&&!test(data[k]))throw Error('Invalid archive section: '+k+'.');
 // Preserve unknown fields within valid records; reject unknown top-level sections
 // so an unrelated archive cannot silently introduce unsupported state.
 for(const k of Object.keys(data))if(!['version','attempt','submitted','hints','saved','custom',...Object.keys(checks)].includes(k))throw Error('Unknown archive section: '+k+'.');
 return data;
};
const archiveEnvelope=data=>({format:CLASSICAL_ARCHIVE_FORMAT,backupVersion:1,exportedAt:new Date().toISOString(),archive:data});
const archiveParse=raw=>{
 if(raw.length>4*1024*1024)throw Error('Backup exceeds the 4 MiB text limit.');
 let value;try{value=JSON.parse(raw);}catch{throw Error('Invalid JSON.');}
 if(value?.format!==undefined){if(value.format!==CLASSICAL_ARCHIVE_FORMAT||value.backupVersion!==1)throw Error('Wrong backup format or unsupported backup version.');value=value.archive;}
 return archiveValidate(value);
};
const archiveCounts=data=>[
 ['Construction notes',Object.keys(data.notebook||{}).length],
 ['Historical review events',Object.values(data.libraryStudy||{}).reduce((n,r)=>n+r.history.length,0)],
 ['Personal dossiers',(data.personalDossiers||[]).length],
 ['Bibliography entries',(data.philology?.references||[]).length],
 ['Curriculum cycles',Object.values(data.curriculum||{}).filter(r=>r.completedAt).length],
 ['Scored grammar responses',(data.adaptive?.history||[]).length],
 ['Extended reading records',Object.keys(data.extendedCorpus||{}).length],
 ['Vocabulary review events',Object.values(data.historicalVocabReviews||{}).reduce((n,r)=>n+r.history.length,0)],
 ['Aligned research annotations',Object.values(data.researchApparatus||{}).reduce((n,r)=>n+r.alignments.length,0)],
 ['Scholarly reader notes',Object.values(data.scholarNotes||{}).reduce((n,r)=>n+r.length,0)],
 ['Pack-linked notes and reviews',Object.keys(data.packStudy||{}).length]
];
const readingPrefs=data=>({compact:false,font:'standard',...data.readingPreferences});
const ArchiveDesk=({data,persist,onRestore})=>{
 const [raw,setRaw]=useState(''),[candidate,setCandidate]=useState(null),[confirmed,setConfirmed]=useState(false),[status,setStatus]=useState(''),[busy,setBusy]=useState(false);
 const prefs=readingPrefs(data);
 const stage=text=>{setRaw(text);setCandidate(null);setConfirmed(false);setStatus('');};
 const inspect=text=>{try{const validated=archiveParse(text);setCandidate(validated);setConfirmed(false);setStatus('Backup validated. No changes have been made.');}catch(e){setCandidate(null);setConfirmed(false);setStatus(e.message||'Backup rejected.');}};
 const readFile=async file=>{if(!file)return;setBusy(true);try{if(file.size>4*1024*1024)throw Error('Backup exceeds the 4 MiB file limit.');const content=await file.text();stage(content);inspect(content);}catch(e){stage('');setStatus(e.message||'Unable to read backup file.');}finally{setBusy(false);}};
 const prior=()=>{try{return localStorage.getItem(CLASSICAL_RECOVERY_KEY);}catch{return null;}};
 const restore=()=>{if(!candidate||!confirmed)return;try{onRestore(candidate);stage('');setStatus('Classical archive restored. Previous saved archive retained as a recovery copy.');}catch(e){setStatus(e.message||'Restore failed; current archive retained.');}};
 return <section style={classicalCard}><h2>Classical archive and preferences</h2><p>Back up the complete local Classical archive, including attempts, review histories, dossiers, translations, references and settings. Mandarin, cloud credentials and other applications are excluded. Backup files can contain private research notes and links; store them securely.</p>
 <h3>Current archive</h3>{archiveCounts(data).map(([label,n])=><p key={label}>{label}: {n}</p>)}
 <ClassicalButton onClick={()=>classicalDownload(JSON.stringify(archiveEnvelope(data),null,2),'athenaeum-classical-backup.json')}>Download complete Classical backup (.json)</ClassicalButton>
 <h3>Restore a backup</h3><p>Restore replaces this entire Classical archive, not a merge. Validate before confirming. A local pre-restore copy must be saved successfully before replacement; if browser storage is full, restoration is refused.</p>
 <label>Choose backup JSON<input type="file" accept=".json,application/json" aria-label="Choose backup JSON" disabled={busy} style={classicalField} onChange={e=>{const f=e.target.files?.[0];e.target.value='';readFile(f);}}/></label>
 <label>Or paste backup JSON<textarea aria-label="Backup JSON" style={classicalField} rows={5} value={raw} onChange={e=>stage(e.target.value)}/></label>
 <ClassicalButton disabled={!raw.trim()||busy} onClick={()=>inspect(raw)}>Validate backup</ClassicalButton>
 {candidate&&<div style={{border:'1px solid #57534e',padding:12,marginTop:12}}><h4>Replacement preview</h4>{archiveCounts(candidate).map(([label,n])=><p key={label}>{label}: {n}</p>)}<label style={{display:'block'}}><input type="checkbox" checked={confirmed} onChange={e=>setConfirmed(e.target.checked)}/> Replace the current Classical archive with this backup.</label><ClassicalButton disabled={!confirmed||busy} onClick={restore}>Restore validated archive</ClassicalButton></div>}
 <h3>Recovery copy</h3><p>The recovery copy contains the saved archive immediately before the last successful or attempted replacement. Download it for a durable backup; it can be validated and restored like any other archive. Invalid original data can be downloaded for manual recovery.</p>
 <div style={{display:'flex',flexWrap:'wrap',gap:8}}><ClassicalButton disabled={prior()===null} onClick={()=>classicalDownload(prior()||'','athenaeum-classical-pre-restore.json')}>Download previous saved archive</ClassicalButton><ClassicalButton disabled={prior()===null} onClick={()=>{const text=prior()||'';stage(text);inspect(text);}}>Validate previous saved archive</ClassicalButton><ClassicalButton onClick={()=>{try{const original=localStorage.getItem(CLASSICAL_KEY);if(original===null){setStatus('No saved archive exists.');return;}classicalDownload(original,'athenaeum-classical-raw.json');}catch{setStatus('Browser storage could not be read.');}}}>Download raw saved archive</ClassicalButton></div>
 <OfflineControls/><h3>Reading preferences</h3><label>Chinese reading size<select aria-label="Chinese reading size" style={classicalField} value={prefs.font} onChange={e=>persist({readingPreferences:{...prefs,font:e.target.value}})}><option value="small">Small</option><option value="standard">Standard</option><option value="large">Large</option></select></label><label><input type="checkbox" checked={prefs.compact} onChange={e=>persist({readingPreferences:{...prefs,compact:e.target.checked}})}/> Compact workspace navigation</label>
 {status&&<p role="status">{status}</p>}</section>;
};

/* v0.9 release preparation: local help with an explicit distinction between
   research exposure, practice results and historical verification. */

/* Offline installation is opt-in and scoped to the preview. Static resources
   only; the research archive remains in localStorage, never in Cache Storage. */
const OFFLINE_CACHE='contextual-ranker-test-shell-v21-contextual-ranker';
const offlineScope=()=>new URL('./',window.location.href).href;
const offlineAssets=()=>['./index.html','./src/App.jsx','./vendor/react.development.js','./vendor/react-dom.development.js','./vendor/babel.min.js','./vendor/lucide.js','./icons/pain-icon.svg','./context-worker.js','./context-ranker.js','./packs/modern-context-evidence-1.0.1.json','./packs/classical-context-evidence-1.0.0.json','./packs/joint-context-evidence-1.0.0.json'].map(p=>new URL(p,offlineScope()).href);
const offlineSupported=()=>window.isSecureContext&&'serviceWorker' in navigator&&'caches' in window;
// Read-only inspection of the existing shell. No external requests or cache writes.
const inspectOfflineShell=async()=>{
 if(!offlineSupported())return {state:'unknown',installed:false,message:'Offline installation unavailable in this browser or insecure context.'};
 try{
  const reg=await navigator.serviceWorker.getRegistration(offlineScope());
  const own=reg?.scope===offlineScope()&&reg.active?.scriptURL===new URL('./offline-worker.js',offlineScope()).href;
  const cache=await caches.has(OFFLINE_CACHE)?await caches.open(OFFLINE_CACHE):null;
  const complete=!!cache&&(await Promise.all(offlineAssets().map(async u=>{const response=await cache.match(u);return !!response&&response.ok;}))).every(Boolean);
  if(reg?.scope===offlineScope()&&reg.waiting)return {state:'unknown',installed:!!own,message:'Update cached. Close all Classical preview tabs and reopen to activate the new release.'};
  if(!own||!complete)return {state:'missing',installed:!!own,message:'Offline shell not ready. Install while connected.'};
  if(navigator.serviceWorker.controller!==reg.active)return {state:'missing',installed:true,message:'Offline shell cached; reload this preview to activate it.'};
  return {state:'ready',installed:true,message:'Offline shell ready.'};
 }catch{return {state:'unknown',installed:false,message:'Could not check offline availability.'};}
};
const OfflineStudyContext=React.createContext(null);
const offlinePinKey=p=>p.kind+':'+p.id;
const offlineTarget=(data,kind,id)=>{
 const match=entries=>entries.find(x=>x.id===id);
 let item,title,urls=[],exercises=false,speech=false,localText=true;
 if(kind==='guided'&&id==='guided'){item=classicalGuided;urls=[classicalSourceURL(item)];exercises=true;speech=true;}
 else if(kind==='custom'&&id==='custom'&&data.custom){item=data.custom;urls=[philoSafeURL(item.source)].filter(Boolean);exercises=true;}
 else if(kind==='library'||kind==='schedule'){item=match(CLASSICAL_LIBRARY);exercises=true;if(kind==='schedule'&&!data.libraryStudy?.[id]?.round?.submitted)title='Scheduled historical reading';}
 else if(kind==='corpus'){item=match(EXTENDED_CORPUS);exercises=true;}
 else if(kind==='scholar'){item=match(SCHOLAR_DOCUMENTS);exercises=EXTENDED_CORPUS.some(x=>x.id===id)||CLASSICAL_LIBRARY.some(x=>x.id===id)||id==='justice-1907';speech=id==='justice-1907';}
 else if(kind==='dossier'&&id===CLASSICAL_DOSSIER.id){item=CLASSICAL_DOSSIER;urls=[...item.passages.map(x=>x.url),item.recall.url];exercises=true;}
 else if(kind==='personal'){item=match(personalDossiers(data));if(item){localText=item.passages.some(x=>!!x.text.trim());urls=[...item.passages,...item.references].map(x=>x.url);}}
 if(!item)return null;
 if(item.url)urls.push(item.url);
 const remoteAudio=urls.some(u=>typeof u==='string'&&/\.(mp3|wav|ogg|oga|opus|m4a|aac|flac|webm)(?:[?#]|$)/i.test(u));
 return {kind,id,title:title||item.title,localText,exercises,speech,remoteAudio,external:urls.some(Boolean)};
};
const useOfflineShellCheck=()=>{
 const [shell,setShell]=useState({state:'unknown',message:'Checking offline availability…'});
 const sequence=useRef(0);
 const refresh=useCallback(async()=>{const n=++sequence.current;setShell({state:'unknown',message:'Checking offline availability…'});const result=await inspectOfflineShell();if(n===sequence.current)setShell(result);},[]);
 useEffect(()=>{
  refresh();
  for(const name of ['focus','online','offline'])window.addEventListener(name,refresh);
  navigator.serviceWorker?.addEventListener('controllerchange',refresh);
  return()=>{++sequence.current;for(const name of ['focus','online','offline'])window.removeEventListener(name,refresh);navigator.serviceWorker?.removeEventListener('controllerchange',refresh);};
 },[refresh]);
 return {shell,refresh};
};
const OfflineStudyControl=({kind,id})=>{
 const ctx=React.useContext(OfflineStudyContext);
 const [open,setOpen]=useState(false);
 const target=offlineTarget(ctx.data,kind,id);
 if(!target)return null;
 const key=offlinePinKey(target),pinned=ctx.pins.some(p=>offlinePinKey(p)===key);
 const local=ctx.shell.state==='ready'&&ctx.saved?'Available offline':ctx.shell.state==='missing'?'Needs connection':'Not verified';
 const status=[['Text',target.localText?local:'Not available'],['Notes',local],['Exercises',target.exercises?local:'Not available'],['Audio',target.remoteAudio?'Needs connection':target.speech?'Not verified':'Not available'],['External scans and sources',target.external?'Needs connection':'Not available']];
 const ready=target.localText&&local==='Available offline';
 return <aside aria-label="Offline study availability" style={{borderTop:'1px solid #44403c',margin:'10px 0',padding:'8px 0',fontSize:14}}>
  <div style={{display:'flex',gap:8,flexWrap:'wrap',alignItems:'center'}}>
   <ClassicalButton aria-pressed={pinned} disabled={!ctx.saved} onClick={()=>{ctx.toggle({kind,id});setOpen(true);ctx.refresh();}}>{pinned?'Unpin offline study':'Pin for offline study'}</ClassicalButton>
   <ClassicalButton aria-expanded={open} onClick={()=>{setOpen(!open);if(!open)ctx.refresh();}}>Offline availability</ClassicalButton>
  </div>
  {open&&<div style={{padding:'8px 0',color:'#d6d3d1'}}>
   <p role="status" style={{color:'#fda4af'}}>{ctx.shell.state!=='ready'?ctx.shell.message:!ctx.saved?'Local archive not verified; save or recover before relying on offline study.':ready?'Ready for offline study — local material only.':'No local passage text available.'}</p>
   <dl style={{display:'grid',gridTemplateColumns:'minmax(0,1fr) minmax(0,1fr)',gap:'4px 12px'}}>{status.map(([label,value])=><React.Fragment key={label}><dt>{label}</dt><dd style={{margin:0}}>{value}</dd></React.Fragment>)}</dl>
   <p>Pinning saves a shortcut, not a download. Notes and exercises refer to this device’s saved archive and built-in material; existing answer-reveal rules apply. External files and dictionaries are not cached. Browser speech has not been verified offline.</p>
   <ClassicalButton onClick={ctx.refresh}>Recheck offline availability</ClassicalButton>
  </div>}
 </aside>;
};
const OfflineStudyShortcuts=()=>{
 const ctx=React.useContext(OfflineStudyContext);
 if(!ctx.pins.length)return null;
 return <details style={{margin:'0 0 12px',borderBottom:'1px solid #44403c',padding:'6px 0'}}><summary>Pinned offline study ({ctx.pins.length})</summary>
 <div style={{display:'flex',gap:6,flexWrap:'wrap',padding:'8px 0'}}>{ctx.pins.map(pin=>{const target=offlineTarget(ctx.data,pin.kind,pin.id);return <div key={offlinePinKey(pin)} style={{display:'flex',gap:4,flexWrap:'wrap'}}><ClassicalButton disabled={!target} onClick={()=>ctx.open(pin)}>Open pin: {target?.title||'Unavailable study item'}</ClassicalButton>{!target&&<ClassicalButton disabled={!ctx.saved} onClick={()=>ctx.toggle(pin)}>Remove unavailable pin</ClassicalButton>}</div>;})}</div>
 </details>;
};
const OfflineControls=()=>{
 const [status,setStatus]=useState('Checking offline availability…'),[busy,setBusy]=useState(false),[installed,setInstalled]=useState(false);
 const refresh=async()=>{const result=await inspectOfflineShell();setInstalled(result.installed);setStatus(result.message);};
 useEffect(()=>{refresh();const listener=()=>refresh();navigator.serviceWorker?.addEventListener('controllerchange',listener);window.addEventListener('focus',listener);return()=>{navigator.serviceWorker?.removeEventListener('controllerchange',listener);window.removeEventListener('focus',listener);};},[]);
 const enable=async()=>{
  if(!offlineSupported()||busy)return;setBusy(true);setStatus('Installing local application shell…');
  try{
   const reg=await navigator.serviceWorker.register('./offline-worker.js',{scope:'./',updateViaCache:'none'});
   const worker=reg.installing||reg.waiting||reg.active;
   if(worker&&worker.state!=='activated'&&worker.state!=='installed')await new Promise((resolve,reject)=>{
    const check=()=>{if(['activated','installed'].includes(worker.state)){worker.removeEventListener('statechange',check);resolve();}else if(worker.state==='redundant'){worker.removeEventListener('statechange',check);reject(Error('Offline installation failed'));}};
    worker.addEventListener('statechange',check);check();
   });
   if(reg.waiting){setStatus('Updated shell waiting. Close other preview tabs and reopen to activate.');setInstalled(true);return;}
   if(!(await caches.has(OFFLINE_CACHE))){setStatus('Shell version differs or cache is missing. Remove the offline shell, close all preview tabs, reopen online and install again.');return;}
   const cache=await caches.open(OFFLINE_CACHE);
   if(!(await Promise.all(offlineAssets().map(u=>cache.match(u)))).every(Boolean)){setStatus('Offline shell incomplete. Remove it, close all preview tabs, reopen online and install again.');return;}
   await refresh();
  }catch{setStatus('Offline installation failed. Reconnect and try again.');}finally{setBusy(false);}
 };
 const checkUpdate=async()=>{
  if(!offlineSupported()||busy)return;setBusy(true);
  try{
   const reg=await navigator.serviceWorker.getRegistration(offlineScope());
   if(reg?.scope!==offlineScope()){setStatus('No Classical offline worker installed. Install while connected.');return;}
   await reg.update();
   const worker=reg.installing;
   if(worker)await new Promise((resolve,reject)=>{const check=()=>{if(['installed','activated'].includes(worker.state)){worker.removeEventListener('statechange',check);resolve();}else if(worker.state==='redundant'){worker.removeEventListener('statechange',check);reject(Error('Update failed'));}};worker.addEventListener('statechange',check);check();});
   if(reg.waiting){setStatus('Update cached. Close all Classical preview tabs and reopen to activate the new release.');return;}
   await refresh();
  }catch{setStatus('Update check failed. Existing cached release retained where available.');}finally{setBusy(false);}
 };
 const remove=async()=>{
  setBusy(true);try{const reg=await navigator.serviceWorker.getRegistration(offlineScope());if(reg?.scope===offlineScope())await reg.unregister();for(const key of await caches.keys())if(key.startsWith('contextual-ranker-test-shell-'))await caches.delete(key);setInstalled(false);setStatus('Offline shell removed. Reload while online. Research data has not been changed.');}catch{setStatus('Could not remove offline shell.');}finally{setBusy(false);}
 };
 return <section><h3>Offline application shell</h3><p>Install while connected to retain the preview interface and built-in readings for offline reload. External dictionaries, source links, remote fonts and cloud services are not cached. The browser or another application on this origin may evict cached files; keep separate research backups.</p><p role="status">{status}</p><div style={{display:'flex',flexWrap:'wrap',gap:8}}><ClassicalButton disabled={busy||!offlineSupported()} onClick={enable}>Install or repair offline shell</ClassicalButton><ClassicalButton disabled={busy||!installed} onClick={remove}>Remove offline shell</ClassicalButton><ClassicalButton disabled={busy} onClick={refresh}>Check offline status</ClassicalButton><ClassicalButton disabled={busy||!installed} onClick={checkUpdate}>Check for offline update</ClassicalButton></div></section>;
};
const LANGUAGE_MODULES=[
 {id:'mandarin',label:'Mandarin',status:'Existing separate preview',storage:'contextual-ranker-test-mandarin-v2',languageTag:'zh-Hans'},
 {id:'classical-chinese',label:'Classical Chinese',status:'Implemented in this preview',storage:CLASSICAL_KEY,languageTag:'zh-Hant'},
 {id:'french',label:'French',status:'Planned; not implemented',storage:'athenaeum-french-v1',languageTag:'fr'},
 {id:'latin',label:'Latin',status:'Planned; not implemented',storage:'athenaeum-latin-v1',languageTag:'la'},
 {id:'ancient-greek',label:'Ancient Greek',status:'Planned; not implemented',storage:'athenaeum-ancient-greek-v1',languageTag:'grc'}
];

/* Optional reference data. One committed record per pack; no shell or user archive writes. */
const PACK_CATALOG=[{id:'classical-chinese-reference',title:'Classical Chinese Dictionary & Grammar',version:'1.1.0',language:'zh-Hant',base:{version:'1.0.0',path:'./packs/classical-chinese-reference-1.0.0.json',bytes:23376,blobSha:'fbda83493f91916eded8a0b36754f014f0bd15e2'},dictionary:{url:'https://raw.githubusercontent.com/alexamies/chinesenotes.com/165b261a2a42540b7b4aaec60859e75e6a9e72de/data/cnotes_zh_en_dict.tsv',bytes:25733240,blobSha:'1960bb42d707939f42c0fc6e8bc96270cead4340'},coverage:'Chinese Notes entries explicitly tagged Literary Chinese, plus original editorial glosses and grammar. This is not a transcription of Wang Li’s dictionary.'},{id:'modern-mandarin-reference',title:'Modern Mandarin Dictionary & Grammar',version:'1.1.0',language:'zh-Hans',base:{version:'1.0.0',path:'./packs/modern-mandarin-reference-1.0.0.json',bytes:26603,blobSha:'e5ab750e42add5deb332a10824cfedcfa47b2c94'},dictionary:{url:'https://raw.githubusercontent.com/alexamies/chinesenotes.com/165b261a2a42540b7b4aaec60859e75e6a9e72de/data/cnotes_zh_en_dict.tsv',bytes:25733240,blobSha:'1960bb42d707939f42c0fc6e8bc96270cead4340'},coverage:'Chinese Notes Modern Chinese subset plus 22 original contextual glosses and 20 grammar constructions.'}];
const PACK_DB='contextual-ranker-test-language-packs-v1';
const packKey=(id,entry)=>id+':'+entry;
const packValidate=(v,d,exact=false)=>{
 if(!v||v.format!=='athenaeum-language-pack'||v.schema!==1||v.id!==d.id||v.language!==d.language||typeof v.version!=='string'||!/^\d+\.\d+\.\d+$/.test(v.version)||(exact&&v.version!==d.version)||!Array.isArray(v.entries)||!v.entries.length||v.entries.length>500000)throw Error('Invalid pack metadata.');
 const ids=new Set();let dict=0,grammar=0;
 for(const e of v.entries){if(!e||!['dictionary','grammar'].includes(e.kind)||!['id','term','reading','meaning','example','translation','source'].every(k=>typeof e[k]==='string')||!/^[-a-z0-9]+$/.test(e.id)||ids.has(e.id)||!e.term.trim()||!e.meaning.trim()||!e.source.trim())throw Error('Invalid or duplicate reference entry.');ids.add(e.id);if(e.kind==='dictionary')dict++;else grammar++;}
 if(!dict||!grammar)throw Error('Missing dictionary or grammar data.');return v;
};
const packDigest=async(bytes,algorithm='SHA-256')=>Array.from(new Uint8Array(await crypto.subtle.digest(algorithm,bytes)),b=>b.toString(16).padStart(2,'0')).join('');
const packVerifyBytes=async(bytes,d)=>{if(bytes.length!==d.bytes)throw Error('Incomplete or unexpected download size.');const prefix=new TextEncoder().encode('blob '+bytes.length+'\0');const all=new Uint8Array(prefix.length+bytes.length);all.set(prefix);all.set(bytes,prefix.length);if(await packDigest(all,'SHA-1')!==d.blobSha)throw Error('Reference data checksum mismatch.');};
const packVerify=async(raw,d)=>packVerifyBytes(new TextEncoder().encode(raw),d);
const packFetchBytes=async(url,descriptor,signal)=>{const res=await fetch(url,{cache:'no-store',credentials:'omit',signal});if(!res.ok)throw Error('Reference download failed.');const bytes=new Uint8Array(await res.arrayBuffer());await packVerifyBytes(bytes,descriptor);return bytes;};
const CN_ATTRIBUTION='Chinese Notes (Fo Guang Shan 佛光山, 2013–2025); CC BY-SA 3.0; Literary Chinese subset. Converted from TSV; traditional headword preferred, original English gloss retained.';
// Upstream IDs are not always unique. Collapse identical senses, retain distinct
// meanings with content-derived suffixes, and keep the first original ID stable.
const cnSenseSuffix=s=>{let h=14695981039346656037n;for(const c of s){h=BigInt.asUintN(64,(h^BigInt(c.codePointAt(0)))*1099511628211n);}return h.toString(16).padStart(16,'0');};
const cnDictionaryEntries=(raw,modern=false)=>{
 const rows=[],seen=new Map(),keys=new Set();
 for(const line of raw.split(/\r?\n/)){
  if(!line||line.startsWith('#'))continue;
  const f=line.split('\t');if(f.length!==16||f[9]!== (modern?'Modern Chinese':'Literary Chinese'))continue;
  const [id,simp,trad,reading,meaning]=f;
  if(!/^\d+$/.test(id)||!simp||simp==='\\N'||!meaning||meaning==='\\N')continue;
  const term=modern?simp:trad&&trad!=='\\N'?trad:simp,aliases=modern?(trad&&trad!=='\\N'&&trad!==simp?trad:''):(simp===term?'':simp),pronunciation=reading==='\\N'?'':reading,reference=f[14]&&f[14]!=='\\N'?f[14]:'';
  const signature=JSON.stringify([term,aliases,pronunciation,meaning,reference]);
  let group=seen.get(id);if(!group){group=new Set();seen.set(id,group);}if(group.has(signature))continue;
  const key='cn-'+id+(group.size?'-'+cnSenseSuffix(signature):'');if(keys.has(key))throw Error('Ambiguous dictionary sense key.');
  group.add(signature);keys.add(key);
  rows.push({id:key,kind:'dictionary',term,aliases,reading:pronunciation,meaning,example:'',translation:'',source:(modern?CN_ATTRIBUTION.replace('Literary Chinese subset','Modern Chinese subset').replace('traditional headword preferred','simplified headword preferred'):CN_ATTRIBUTION)+' Entry '+id+'.'+(reference?' Upstream reference: '+reference:'')});
 }
 if(rows.length<1000)throw Error('Dictionary subset incomplete: '+rows.length+' entries.');return rows;
};
const packDownload=async(d,signal,onStatus,sourceProvider)=>{
 const baseBytes=await packFetchBytes(new URL(d.base.path,offlineScope()),d.base,signal);
 const base=packValidate(JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(baseBytes)),{...d,version:d.base.version},true);
 const modern=d.language==='zh-Hans';onStatus('Downloading the '+(modern?'Modern Mandarin':'Literary Chinese')+' dictionary (24.5 MiB)…');
 const sourceBytes=await (sourceProvider?sourceProvider(d.dictionary):packFetchBytes(d.dictionary.url,d.dictionary,signal));
 if(signal.aborted)throw Error('Installation cancelled.');
 onStatus('Indexing English definitions and historical lexical senses…');
 const entries=cnDictionaryEntries(new TextDecoder('utf-8',{fatal:true}).decode(sourceBytes),modern);
 const result={...base,version:d.version,entries:[...base.entries,...entries],sources:[{id:'chinese-notes',attribution:modern?CN_ATTRIBUTION.replace('Literary Chinese subset','Modern Chinese subset').replace('traditional headword preferred','simplified headword preferred'):CN_ATTRIBUTION,url:d.dictionary.url,license:'https://creativecommons.org/licenses/by-sa/3.0/',upstreamBlob:d.dictionary.blobSha,entryCount:entries.length}]};
 packValidate(result,d,true);
 const raw=JSON.stringify(result),bytes=new TextEncoder().encode(raw);return {id:d.id,raw,bytes:bytes.length,sha256:await packDigest(bytes)};
};
const packDatabase=()=>new Promise((resolve,reject)=>{const q=indexedDB.open(PACK_DB,1);q.onupgradeneeded=()=>q.result.createObjectStore('downloads',{keyPath:'id'});q.onsuccess=()=>resolve(q.result);q.onerror=()=>reject(q.error);q.onblocked=()=>reject(Error('Pack storage blocked.'));});
const packRead=async d=>{const db=await packDatabase();try{return await new Promise((resolve,reject)=>{const q=db.transaction('downloads','readonly').objectStore('downloads').get(d.id);q.onsuccess=()=>{try{const row=q.result;if(!row){resolve(null);return;}if(typeof row.raw!=='string'||new TextEncoder().encode(row.raw).length!==row.bytes)throw Error('Stored pack incomplete.');const parsed=packValidate(JSON.parse(row.raw),d);const verify=parsed.version===d.base.version?packVerify(row.raw,d.base):row.sha256?packDigest(new TextEncoder().encode(row.raw)).then(h=>{if(h!==row.sha256)throw Error('Stored pack checksum mismatch.');}):Promise.reject(Error('Stored pack verification metadata missing.'));verify.then(()=>resolve({data:parsed,bytes:row.bytes}),reject);}catch(e){reject(e);}};q.onerror=()=>reject(q.error);});}finally{db.close();}};
const packWrite=async(d,row,signal)=>{const db=await packDatabase();try{await new Promise((resolve,reject)=>{if(signal?.aborted){reject(Error('Installation cancelled.'));return;}const tx=db.transaction('downloads','readwrite');const abort=()=>{try{tx.abort();}catch{}};signal?.addEventListener('abort',abort,{once:true});const finish=()=>signal?.removeEventListener('abort',abort);tx.oncomplete=()=>{finish();resolve();};tx.onabort=tx.onerror=()=>{finish();reject(tx.error||Error('Pack transaction failed.'));};const store=tx.objectStore('downloads');if(row)store.put(row);else store.delete(d.id);if(PACK_CATALOG.some(p=>p.id===d.id)){if(row)store.delete(d.id+':removed');else store.put({id:d.id+':removed',removed:true});}});}finally{db.close();}};
/* Default Chinese reference setup. Keep explicit removal separate from personal archives.
   A conditional transaction prevents late downloads from resurrecting removed packs. */
const DEFAULT_PACK_POLICY=PACK_DB+'-automatic';
const defaultPackActive=new Set();
const defaultPackEnabled=()=>{try{return localStorage.getItem(DEFAULT_PACK_POLICY)!=='off';}catch{return false;}};
const notifyDefaultPack=id=>{window.dispatchEvent(new Event('athenaeum-pack-change'));try{const c=new BroadcastChannel(PACK_DB);c.postMessage(id);c.close();}catch{}};
const defaultPackCandidate=async d=>{
 const db=await packDatabase();try{return await new Promise((resolve,reject)=>{
  const tx=db.transaction('downloads','readonly'),s=tx.objectStore('downloads'),a=s.get(d.id),b=s.get(d.id+':removed');
  tx.oncomplete=()=>{const row=a.result;if(b.result)resolve(null);else if(!row)resolve({old:null});else if(row.bytes===d.base.bytes)resolve({old:row.raw});else resolve(null);};
  tx.onerror=tx.onabort=()=>reject(tx.error||Error('Pack availability check failed.'));
 });}finally{db.close();}
};
const defaultPackCommit=async(d,row,expected,signal)=>{
 const db=await packDatabase();try{return await new Promise((resolve,reject)=>{
  if(signal.aborted||!defaultPackEnabled()){resolve(false);return;}
  const tx=db.transaction('downloads','readwrite'),s=tx.objectStore('downloads'),a=s.get(d.id),b=s.get(d.id+':removed');let committed=false;
  const abort=()=>{try{tx.abort();}catch{}};
  signal.addEventListener('abort',abort,{once:true});
  const finish=()=>signal.removeEventListener('abort',abort);
  tx.oncomplete=()=>{finish();resolve(committed);};tx.onerror=tx.onabort=()=>{finish();reject(tx.error||Error('Default pack installation cancelled.'));};
  b.onsuccess=()=>{if(signal.aborted||!defaultPackEnabled()||b.result)return;const existing=a.result;if((expected===null&&!existing)||(expected!==null&&existing?.raw===expected)){s.put(row);committed=true;}};
 });}finally{db.close();}
};
const DefaultPackSetup=()=>{
 const [status,setStatus]=useState(''),[running,setRunning]=useState(false),[retry,setRetry]=useState(0);
 const active=useRef(null);
 useEffect(()=>{
  let mounted=true,working=false;
  const run=async()=>{
   if(working||!mounted||!defaultPackEnabled())return;working=true;
   const c=new AbortController();active.current=c;
   let source=null,failures=[];
   const sharedSource=d=>source||(source=packFetchBytes(d.url,d,c.signal));
   try{
    const pending=[];
    for(const d of PACK_CATALOG){try{const candidate=await defaultPackCandidate(d);if(candidate){if(candidate.old!==null)await packRead(d);pending.push([d,candidate]);}}catch(e){failures.push(d.title+': '+(e.message||'Storage error'));}}
    if(!mounted||c.signal.aborted||!defaultPackEnabled())return;
    if(!pending.length){if(failures.length)setStatus('Chinese reference setup needs attention. '+failures.join('; '));else setStatus('');return;}
    if(!navigator.onLine){setStatus('Chinese reference setup is waiting for an internet connection.');return;}
    setRunning(true);
    for(const [d,candidate] of pending){
     if(c.signal.aborted||!defaultPackEnabled())break;
     defaultPackActive.add(d.id);notifyDefaultPack(d.id);
     setStatus('Preparing '+d.title+' — full available dictionary and grammar…');
     try{const row=await packDownload(d,c.signal,()=>{},sharedSource);await defaultPackCommit(d,row,candidate.old,c.signal);}
     catch(e){if(!c.signal.aborted)failures.push(d.title+': '+(e.message||'Download failed'));}
     finally{defaultPackActive.delete(d.id);notifyDefaultPack(d.id);}
    }
    if(mounted&&!c.signal.aborted)setStatus(failures.length?'Chinese reference setup incomplete. Existing downloads retained. Retry or open Manage packs. '+failures.join('; '):'Chinese reference setup complete. Both default packs are ready unless previously removed.');
   }catch(e){if(mounted&&!c.signal.aborted)setStatus('Chinese reference setup could not start. Retry or open Manage packs. '+(e.message||''));}
   finally{working=false;if(active.current===c)active.current=null;if(mounted)setRunning(false);}
  };
  run();window.addEventListener('online',run);
  return()=>{mounted=false;active.current?.abort();window.removeEventListener('online',run);};
 },[retry]);
 const cancel=()=>{try{localStorage.setItem(DEFAULT_PACK_POLICY,'off');}catch{}active.current?.abort();setRunning(false);setStatus('Automatic reference setup cancelled. Installed packs retained; install manually in Manage packs.');};
 const restart=()=>{try{localStorage.removeItem(DEFAULT_PACK_POLICY);}catch{}setRetry(n=>n+1);};
 if(!status)return null;
 return <aside aria-label="Chinese reference setup" style={{padding:'8px 14px',background:'#211b16',color:'#f5e8d1',fontSize:14}}><span role="status">{status}</span> {running?<ClassicalButton onClick={cancel}>Cancel automatic setup</ClassicalButton>:<><ClassicalButton onClick={restart}>Retry automatic setup</ClassicalButton><ClassicalButton onClick={()=>setStatus('')}>Dismiss setup notice</ClassicalButton></>}</aside>;
};
/* User-owned, locally imported dictionary data; no network request or PDF upload. */
const privateDescriptor=d=>({id:d.id+':private'});
const privateValidate=(v,d)=>{
 if(!v||v.format!=='athenaeum-private-reference'||v.schema!==1||v.packId!==d.id||!Array.isArray(v.entries)||!v.entries.length||v.entries.length>100000)throw Error('Invalid private reference file.');
 const ids=new Set();
 for(const e of v.entries){
  if(!e||!/^private-[a-z0-9]+(?:-[a-z0-9]+)*$/.test(e.id)||ids.has(e.id)||!['dictionary','grammar'].includes(e.kind)||!['id','term','reading','meaning','example','translation','source','locator'].every(k=>typeof e[k]==='string')||!e.term.trim()||!e.meaning.trim()||!e.source.trim()||!e.locator.trim()||e.term.length>256||e.meaning.length>16000||e.locator.length>512||e.source.length>1024)throw Error('Invalid or duplicate private entry; source, locator and English meaning are required.');
  ids.add(e.id);
 }
 return v;
};
const privateRead=async d=>{const db=await packDatabase();try{return await new Promise((resolve,reject)=>{
 const q=db.transaction('downloads','readonly').objectStore('downloads').get(privateDescriptor(d).id);
 q.onerror=()=>reject(q.error);q.onsuccess=async()=>{try{const row=q.result;if(!row){resolve(null);return;}const bytes=new TextEncoder().encode(row.raw);if(bytes.length!==row.bytes||await packDigest(bytes)!==row.sha256)throw Error('Private reference checksum mismatch.');resolve({data:privateValidate(JSON.parse(row.raw),d),bytes:row.bytes});}catch(e){reject(e);}};
 });}finally{db.close();}};
const privateInstall=async(d,file,signal)=>{
 if(file.size>64*1024*1024)throw Error('Private data file exceeds 64 MiB.');
 const raw=await file.text(),bytes=new TextEncoder().encode(raw);privateValidate(JSON.parse(raw),d);
 const sha256=await packDigest(bytes);if(signal.aborted)throw Error('Private import cancelled.');
 await packWrite(privateDescriptor(d),{id:privateDescriptor(d).id,raw,bytes:bytes.length,sha256},signal);
};
const PackManager=({data,persist})=>{
 const ctx=React.useContext(OfflineStudyContext);
 const [selected,setSelected]=useState(PACK_CATALOG[0].id),[download,setDownload]=useState(null),[checking,setChecking]=useState(true),[busy,setBusy]=useState(false),[status,setStatus]=useState(''),[query,setQuery]=useState(''),[kind,setKind]=useState('dictionary'),[entryId,setEntryId]=useState(''),[note,setNote]=useState(''),[example,setExample]=useState(''),[revealed,setRevealed]=useState(false);
 const controller=useRef(null),generation=useRef(0),channel=useRef(null),operation=useRef(false);
 const [privateData,setPrivateData]=useState(null),[privateFile,setPrivateFile]=useState(null),[privateError,setPrivateError]=useState('');
 const d=PACK_CATALOG.find(p=>p.id===selected),study=data.packStudy||{};
 const refresh=useCallback(async()=>{const n=++generation.current;setChecking(true);const results=await Promise.allSettled([packRead(d),privateRead(d)]);if(n!==generation.current)return;const [pub,local]=results;setDownload(pub.status==='fulfilled'?pub.value:null);if(pub.status==='rejected')setStatus('Pack unavailable or damaged. Reinstall to repair.');setPrivateData(local.status==='fulfilled'?local.value:null);setPrivateError(local.status==='rejected'?'Private reference unavailable or damaged. Reimport to repair.':'');setChecking(false);},[d]);
 useEffect(()=>{refresh();const c=typeof BroadcastChannel==='function'?new BroadcastChannel(PACK_DB):null;channel.current=c;if(c)c.onmessage=refresh;window.addEventListener('focus',refresh);window.addEventListener('athenaeum-pack-change',refresh);return()=>{++generation.current;controller.current?.abort();c?.close();window.removeEventListener('focus',refresh);window.removeEventListener('athenaeum-pack-change',refresh);};},[refresh]);
 const install=async()=>{if(operation.current)return;operation.current=true;const c=new AbortController();controller.current=c;setBusy(true);setStatus('Downloading and validating reference data…');try{const row=await packDownload(d,c.signal,setStatus);if(c.signal.aborted)throw Error('Installation cancelled.');await packWrite(d,row,c.signal);setStatus('Pack installed successfully.');channel.current?.postMessage(d.id);await refresh();}catch(e){setStatus(c.signal.aborted?'Installation cancelled. Previous download retained.':'Installation failed. Previous download retained. '+(e.message||''));}finally{controller.current=null;operation.current=false;setBusy(false);}};
 const remove=async()=>{if(operation.current)return;operation.current=true;setBusy(true);try{await packWrite(d,null);setDownload(null);setRevealed(false);setStatus('Download removed. Personal notes, examples and review history retained.');channel.current?.postMessage(d.id);await refresh();}catch(e){setStatus('Removal failed. Previous download retained.');}finally{operation.current=false;setBusy(false);}};
 const importPrivate=async()=>{if(operation.current||!privateFile)return;operation.current=true;const c=new AbortController();controller.current=c;setBusy(true);try{await privateInstall(d,privateFile,c.signal);setPrivateFile(null);setRevealed(false);setStatus('Private reference imported. Files never left this device.');channel.current?.postMessage(d.id);await refresh();}catch(e){setStatus(c.signal.aborted?'Private import cancelled. Previous data retained.':'Private import failed. Previous data retained. '+(e.message||''));}finally{controller.current=null;operation.current=false;setBusy(false);}};
 const removePrivate=async()=>{if(operation.current)return;operation.current=true;setBusy(true);try{await packWrite(privateDescriptor(d),null);setPrivateData(null);setRevealed(false);setStatus('Private reference removed. Notes and review history retained.');channel.current?.postMessage(d.id);await refresh();}catch(e){setStatus('Private reference removal failed.');}finally{operation.current=false;setBusy(false);}};
 const available=React.useMemo(()=>[...(download?.data.entries||[]),...(privateData?.data.entries||[])],[download,privateData]),entry=available.find(e=>e.id===entryId),key=packKey(d.id,entryId),record=study[key];
 const select=id=>{const k=packKey(d.id,id);setEntryId(id);setNote(study[k]?.note||'');setExample(study[k]?.example||'');setRevealed(false);};
 const save=patch=>{if(!ctx?.saved||!entryId)return;const previous=study[key]||{packId:d.id,entryId,label:entry?.term||entryId,note:'',example:'',queued:false,dueAt:0,history:[]};persist({packStudy:{...study,[key]:{...previous,...patch}}});};
 const grade=async rating=>{if(operation.current||!ctx?.saved||!record?.queued||!revealed||record.dueAt>Date.now()||checking)return;operation.current=true;setBusy(true);try{const isPrivate=entryId.startsWith('private-');const fresh=await (isPrivate?privateRead(d):packRead(d));if(!fresh?.data.entries.some(e=>e.id===entryId)){if(isPrivate)setPrivateData(fresh);else setDownload(fresh);setRevealed(false);return;}const now=Date.now(),dueAt=now+(rating==='again'?1:7)*86400000;save({dueAt,history:[...record.history,{at:new Date(now).toISOString(),rating,dueAt}]});setRevealed(false);}catch{setRevealed(false);setStatus('Review paused: pack cannot be verified.');}finally{operation.current=false;setBusy(false);}};
 const q=query.trim();const matches=React.useMemo(()=>available.filter(e=>e.kind===kind).map(e=>({e,m:lookupRank(e,q)})).filter(x=>x.m).sort((x,y)=>x.m.rank-y.m.rank).map(x=>x.e),[available,kind,q]);
 const saved=Object.values(study).filter(v=>v.packId===d.id);
 return <section style={classicalCard}><h2>Manage packs</h2><p>Modern Mandarin and Classical Chinese install automatically on first connected use. Remove either download independently; deliberately removed packs stay removed. Personal research and review records remain in the Classical archive.</p>
 <label>Language pack<select aria-label="Language pack" style={classicalField} value={selected} disabled={busy} onChange={e=>{setSelected(e.target.value);setEntryId('');setDownload(null);setPrivateData(null);setPrivateFile(null);}}>{PACK_CATALOG.map(p=><option key={p.id} value={p.id}>{p.title}</option>)}</select></label>
 <h3>{d.title}</h3><p>{d.coverage}</p><p>Available version: {d.version} · Download size: {((d.base.bytes+d.dictionary.bytes)/1048576).toFixed(1)} MiB (only selected language senses retained)</p>
 <p>Installed version: {download?.data.version||'Not installed'} · Stored data: {download?(download.bytes/1024).toFixed(1)+' KiB':'0 KiB'}</p>{download&&<p>{download.data.entries.filter(e=>e.kind==='dictionary').length.toLocaleString()} dictionary senses · {download.data.entries.filter(e=>e.kind==='grammar').length} grammar constructions</p>}<p>Dictionary data: <a href="https://www.chinesenotes.com/about" target="_blank" rel="noreferrer">Chinese Notes</a> · <a href="https://creativecommons.org/licenses/by-sa/3.0/" target="_blank" rel="noreferrer">CC BY-SA 3.0</a>. Adaptation: filtered {d.language==='zh-Hans'?'Modern Chinese':'Literary Chinese'} senses, selected {d.language==='zh-Hans'?'simplified':'traditional'} headwords and converted to the local pack format.</p>
 <p role="status">{defaultPackActive.has(d.id)?'Automatic installation in progress…':checking?'Checking pack…':download?(ctx?.shell.state==='ready'?'Available offline':'Downloaded; offline app shell not verified'):'Not installed'}</p>
 <div style={{display:'flex',gap:8,flexWrap:'wrap'}}><ClassicalButton disabled={busy||checking||defaultPackActive.has(d.id)} onClick={install}>{download?(download.data.version!==d.version?'Update pack':'Reinstall'):'Install'}</ClassicalButton><ClassicalButton disabled={busy||checking||!download} onClick={remove}>Remove download</ClassicalButton>{busy&&controller.current&&<ClassicalButton onClick={()=>controller.current?.abort()}>Cancel installation</ClassicalButton>}</div><p role="status">{status}</p>
 <details><summary>Private dictionary and grammar sources</summary><p>Import a verified, data-only JSON file with English meanings and book/page locators. It stays in this browser and is separate from the public download. Reimport the same stable entry IDs to restore paused reviews. Original scans are not uploaded or automatically transcribed.</p><p>{privateData?privateData.data.entries.length+' private reference entries · '+(privateData.bytes/1024).toFixed(1)+' KiB':'No private reference data installed'}.</p>{privateError&&<p role="status">{privateError}</p>}<label>Private reference JSON<input type="file" accept="application/json,.json" aria-label="Private reference JSON" style={classicalField} disabled={busy||checking} onChange={e=>setPrivateFile(e.target.files?.[0]||null)}/></label><div style={{display:'flex',flexWrap:'wrap',gap:8}}><ClassicalButton disabled={!privateFile||busy||checking} onClick={importPrivate}>{privateData?'Replace private reference':'Import private reference'}</ClassicalButton><ClassicalButton disabled={busy||checking||!privateData} onClick={removePrivate}>Remove private reference</ClassicalButton><ClassicalButton onClick={()=>classicalDownload(JSON.stringify({format:'athenaeum-private-reference',schema:1,packId:d.id,entries:[]},null,2),'private-reference-template.json')}>Download import template</ClassicalButton></div></details>
 {(download||privateData)&&!checking&&<><h3>Offline reference lookup</h3><label>Reference type<select aria-label="Reference type" style={classicalField} value={kind} onChange={e=>{setKind(e.target.value);setQuery('');}}><option value="dictionary">English dictionary</option><option value="grammar">Grammar</option></select></label><label>Search reference<input aria-label="Search reference" style={classicalField} value={query} onChange={e=>setQuery(e.target.value)}/></label><p>{matches.length} matches; showing up to 80. {query.trim()&&matches.some(e=>lookupRank(e,q)?.label==='English-only match')?'Includes English-only matches.':''}</p><div style={{display:'grid',gap:6}}>{matches.slice(0,80).map(e=><ClassicalButton key={e.id} onClick={()=>select(e.id)}>{e.term} — {e.reading}{e.id.startsWith('cn-')?' · Chinese Notes #'+e.id.slice(3):e.id.startsWith('private-')?' · Private edition':''}</ClassicalButton>)}</div></>}
 <h3>Saved notes, examples and reviews</h3>{saved.length===0&&<p>No linked records yet.</p>}{saved.map(v=><div key={v.entryId}><ClassicalButton onClick={()=>select(v.entryId)}>{v.label} — {v.queued?(available.some(e=>e.id===v.entryId)&&!checking?'Review queued':'Review paused — pack unavailable'):'Saved note'}</ClassicalButton>{v.queued&&<p>Due: {new Date(v.dueAt).toLocaleDateString()} · Review events: {v.history.length}</p>}</div>)}
 {entryId&&<section style={{borderTop:'1px solid #57534e',marginTop:16,paddingTop:12}}><h3>{entry?.term||record?.label||entryId}</h3>{entry&&<><p>{entry.reading}{entry.aliases?' · Script variant: '+entry.aliases:''}</p>{(!record?.queued||revealed)&&<><p>{entry.meaning}</p>{entry.example&&<p>{entry.example} — {entry.translation}</p>}<p>{entry.source}{entry.locator?' · '+entry.locator:''}</p></>}</>}
 <label>Personal reference note<textarea aria-label="Personal reference note" style={classicalField} value={note} onChange={e=>setNote(e.target.value)}/></label><label>Saved personal example<textarea aria-label="Saved personal example" style={classicalField} value={example} onChange={e=>setExample(e.target.value)}/></label><ClassicalButton disabled={!ctx?.saved||(!entry&&!record)} onClick={()=>save({note,example})}>Save reference note</ClassicalButton>
 {entry&&!record?.queued&&<ClassicalButton disabled={!ctx?.saved} onClick={()=>{save({note,example,queued:true,dueAt:Date.now()});setRevealed(false);}}>Queue reference review</ClassicalButton>}
 {record?.queued&&(entry&&!checking?<><p>{record.dueAt<=Date.now()?'Review due':'Review scheduled'} · {record.history.length} review events</p><ClassicalButton disabled={record.dueAt>Date.now()} onClick={()=>setRevealed(true)}>Reveal reference answer</ClassicalButton>{revealed&&<><ClassicalButton disabled={busy||!ctx?.saved} onClick={()=>grade('again')}>Review again</ClassicalButton><ClassicalButton disabled={busy||!ctx?.saved} onClick={()=>grade('good')}>Recall successful</ClassicalButton></>}</>:<p>Review paused — pack unavailable. Progress retained.</p>)}</section>}
 </section>;
};
const LanguageRoadmap=({data,persist})=> <section style={classicalCard}><h2>Language modules</h2><p>Registry for future isolated language archives. This does not create any new archive or enable unfinished modules.</p>{LANGUAGE_MODULES.map(m=><article key={m.id}><h3>{m.label}</h3><p>{m.status}</p><p>Language tag: {m.languageTag}</p></article>)}</section>;
const RELEASE_CHECKLIST=[
 ['Learning','Six curriculum cycles, 26 constructed grammar drills, contextual reviews and independent reading records.'],
 ['Research','Eleven reader excerpts, source-linked notes, concordance, dossiers, manually aligned witnesses and translations.'],
 ['Archive','Version 1 Classical archive; backups and explicit replacement remain compatible with previous preview releases.'],
 ['Source provenance','Four transcriptions reread, six checked against search extracts, one exact-text recheck outstanding. No manuscript collation is claimed.'],
 ['Offline upgrades','Check for offline update while online. When an update is waiting, finish and back up research, close every Classical preview tab and reopen. No forced activation; no partial in-place shell repair.'],
 ['Limitations','Chromium desktop and mobile viewport regression tests and Firefox/WebKit smoke checks are automated. Native mobile Safari, screen readers, audible speech and cross-browser offline upgrades still require independent acceptance checks. The root application or browser may evict offline caches.']
];
const ClassicalRelease=()=> <section style={classicalCard}><h2>Classical Desk v1.0 release notes</h2><p>Version 1.0 · 13 December 2026 · Separate local preview. Initial functional release, with the limitations below.</p>{RELEASE_CHECKLIST.map(([title,body])=><article key={title}><h3>{title}</h3><p>{body}</p></article>)}<h3>Historical source audit</h3>{Object.entries(SOURCE_AUDIT).map(([id,[status,detail]])=>{const p=SCHOLAR_DOCUMENTS.find(x=>x.id===id);return <article key={id}><h4>{p?.title||id}</h4><p>{status} — {detail}</p>{p&&<a href={p.url} target="_blank" rel="noreferrer">Source transcription</a>}</article>;})}<ClassicalButton onClick={()=>classicalDownload(['CLASSICAL DESK v1.0','13 December 2026',...RELEASE_CHECKLIST.flatMap(([title,body])=>['',title,body]),'',...Object.entries(SOURCE_AUDIT).map(([id,[status,detail]])=>id+' | '+status+' | '+detail)].join('\n'),'classical-desk-v1-release-notes.txt')}>Download release notes (.txt)</ClassicalButton></section>;
const CLASSICAL_GUIDE=[
 ['Start learning','Use Guided reading to record a first interpretation, reveal optional assistance and save a construction. PAIN offers transfer practice, historical review and contextual vocabulary.'],
 ['Study progressively','Curriculum provides six learning cycles. Adaptive study uses selected-answer grammar drills and self-assessments to suggest practice. A completed cycle or correct drill is not proof of mastery.'],
 ['Read and research','Scholarly reader offers editorial explanations without a prior attempt. Use Extended reading for a first-reading record and revision, or Advanced research for manually aligned textual witnesses and translations. Research exposure may make later readings familiar.'],
 ['Work with sources','Check edition and locator before citing a text. Online transcriptions have not been collated against original manuscripts. Editorial translations, personal notes and imported witnesses are distinct from historical evidence. Reign-year lookup is nominal, not lunar-date conversion.'],
 ['Protect research data','Manage → Archive and preferences exports all local Classical records as JSON. Download regularly and store securely. Backups are not encrypted by the application. Restoration replaces rather than merges the archive; a pre-restore recovery copy is kept locally when storage permits.'],
 ['Use another device','Download a backup on the first device, transfer it securely, validate and restore it on the second. There is no automatic Classical cloud synchronization. Do not use two tabs for simultaneous editing; conflict detection can pause stale saves but does not provide transactional multi-tab locking.'],
 ['Recover a damaged archive','If startup validation fails, existing saved bytes are retained and saving is paused. Download the raw saved archive before attempting repair or restoring a validated backup. On-screen notes may also be exported.'],
 ['Current limitations','The corpus and curated glossaries are small, historical assessments are self-reported, and fixed review intervals are provisional. Offline shell installation is optional. External resources still require a connection. Browser-specific speech playback and screen-reader compatibility are not yet fully verified.']
];
const ClassicalHelp=()=> <section style={classicalCard}><h2>Classical Desk user guide</h2><p>Release preparation · v0.9 · Local preview</p>{CLASSICAL_GUIDE.map(([heading,body])=><section key={heading}><h3>{heading}</h3><p>{body}</p></section>)}<ClassicalButton onClick={()=>classicalDownload(['CLASSICAL DESK — USER GUIDE',...CLASSICAL_GUIDE.flatMap(([heading,body])=>['',heading,body])].join('\n'),'classical-desk-user-guide.txt')}>Download user guide (.txt)</ClassicalButton></section>;
const CLASSICAL_NAV_GROUPS=[
 ['Read',[['main','Guided reading'],['scholar','Scholarly reader'],['library','Historical library'],['corpus','Extended reading']]],
 ['Research',[['research','Advanced research'],['historicalReference','Historical reference'],['dossier','Reading dossiers'],['personal','Personal dossiers'],['philology','Philological workbench'],['references','Reference study']]],
 ['Learn',[['curriculum','Curriculum'],['adaptive','Adaptive study'],['foundations','Foundations'],['notebook','Construction notebook']]],
 ['Manage',[['archive','Archive and preferences'],['help','User guide'],['release','Release notes']]],
 ['Languages',[['languages','Language modules'],['packs','Manage packs'],['lookupStudy','Lookup study']]]
];
const CLASSICAL_REVIEW_GROUPS=[
 ['Review',[['main','Historical transfer review'],['practice','Construction practice'],['schedule','Scheduled reviews'],['vocabReview','Historical vocabulary review'],['adaptive','Adaptive study'],['notebook','Construction notebook']]],
 ['Manage',[['archive','Archive and preferences'],['help','User guide'],['release','Release notes']]],
 ['Languages',[['languages','Language modules'],['packs','Manage packs'],['lookupStudy','Lookup study']]]
];
const ClassicalNav=({review,panel,compact,onSelect})=>{
 const groups=review?CLASSICAL_REVIEW_GROUPS:CLASSICAL_NAV_GROUPS;
 return <nav aria-label="Classical workspaces" style={{display:'grid',gap:8,margin:'12px 0 18px'}}>
 {compact?<label>Workspace<select aria-label="Classical workspace selector" style={classicalField} value={groups.some(([,items])=>items.some(([id])=>id===panel))?panel:''} onChange={e=>onSelect(e.target.value)}><option value="" disabled>Choose workspace</option>{groups.map(([title,items])=><optgroup key={title} label={title}>{items.map(([id,label])=><option key={id} value={id}>{label}</option>)}</optgroup>)}</select></label>:groups.map(([title,items])=><div key={title} style={{display:'flex',flexWrap:'wrap',gap:6,alignItems:'center'}}><span style={{fontSize:13,color:'#a8a29e',minWidth:65}}>{title}</span>{items.map(([id,label])=><ClassicalButton key={id} aria-pressed={panel===id} onClick={()=>onSelect(id)}>{label}</ClassicalButton>)}</div>)}
 </nav>;
};

const ClassicalDesk = ({view,navigate}) => {
    const [initial] = useState(classicalRead);
    const [data,setData] = useState(initial.data);
    const current = useRef(initial.data);
    const [error,setError] = useState(initial.error);
    const writeLocked=useRef(!!initial.error);
    const savedRaw=useRef(initial.raw);
    const [conflict,setConflict]=useState(false);
    const conflictRef=useRef(false);
    const flagConflict=()=>{conflictRef.current=true;setConflict(true);setError('Classical archive changed in another tab. Saving is paused to protect both copies. Download your current in-memory backup before reloading.');};
    useEffect(()=>{
        const observe=e=>{if((e.key===CLASSICAL_KEY||e.key===null)&&e.storageArea===localStorage){try{if(localStorage.getItem(CLASSICAL_KEY)!==savedRaw.current&&!writeLocked.current)flagConflict();}catch{flagConflict();}}};
        window.addEventListener('storage',observe);return()=>window.removeEventListener('storage',observe);
    },[]);
    const [note,setNote] = useState(initial.data.saved?.note || '');
    const [authoring,setAuthoring] = useState(false);
    const [draft,setDraft] = useState({title:'',source:'',text:'',hint1:'',hint2:''});
    const [audioStatus,setAudioStatus] = useState('');
    const [panel,setPanel]=useState('main');
    const [libraryTarget,setLibraryTarget]=useState('');
    const [pinVisit,setPinVisit]=useState(0);
    const workspaceContent=useRef(null);
    const focusWorkspace=()=>workspaceContent.current?.focus();
    const speech = useRef(null);
    useEffect(() => () => {if (speech.current) window.speechSynthesis?.cancel();},[]);
    const persist = patch => {
        const next = {...current.current,...patch}; current.current=next; setData(next);
        if (writeLocked.current||conflictRef.current) return;
        try {
            if(localStorage.getItem(CLASSICAL_KEY)!==savedRaw.current){flagConflict();return;}
            const raw=JSON.stringify(next);
            localStorage.setItem(CLASSICAL_KEY,raw);savedRaw.current=raw;setError('');
        } catch {setError('Local save failed. Changes are on screen only; export your notes before leaving.');}
    };
    const restoreArchive = candidate => {
        const validated=archiveValidate(candidate);
        if(conflictRef.current)throw Error('Restore paused: another tab changed this archive. Back up your on-screen data and reload first.');
        const next=JSON.stringify(validated);
        let previous;
        try {
            previous=localStorage.getItem(CLASSICAL_KEY);
            if(!writeLocked.current&&previous!==savedRaw.current){flagConflict();throw Error('Archive changed');}
            // Keep the existing saved bytes, even if damaged. No other key is changed.
            localStorage.setItem(CLASSICAL_RECOVERY_KEY,previous===null?JSON.stringify(classicalEmpty()):previous);
            localStorage.setItem(CLASSICAL_KEY,next);
        } catch {throw Error('Restore refused: could not save recovery copy or replacement. Existing archive remains intact.');}
        savedRaw.current=next;writeLocked.current=false;current.current=validated;setData(validated);setNote(validated.saved?.note||'');setAuthoring(false);setError('');
    };
    const playModern = () => {
        if (!window.speechSynthesis || !window.SpeechSynthesisUtterance) {setAudioStatus('Speech synthesis unavailable.');return;}
        const voices=window.speechSynthesis.getVoices().filter(v=>/^(zh|cmn)(-|_|$)/i.test(v.lang));
        if (!voices.length) {setAudioStatus('No Mandarin voice available. Install or enable one in your browser or operating system.');return;}
        window.speechSynthesis.cancel();
        const u=new SpeechSynthesisUtterance(classicalGuided.modern);
        u.voice=voices.find(v=>/^(zh|cmn)[-_](TW|CN)/i.test(v.lang)) || voices[0];
        u.lang=u.voice.lang;u.rate=.85;speech.current=u;
        u.onend=()=>{speech.current=null;setAudioStatus('Playback finished.');};
        u.onerror=()=>{speech.current=null;setAudioStatus('Playback stopped or unavailable.');};
        setAudioStatus('Playing modern Mandarin paraphrase…');window.speechSynthesis.speak(u);
    };
    const custom=data.custom;
    const startAuthoring=()=>{
        setDraft(custom?{title:custom.title,source:custom.source,text:custom.text,hint1:custom.hint1,hint2:custom.hint2}:{title:'',source:'',text:'',hint1:'',hint2:''});setAuthoring(true);
    };
    const saveCustom=e=>{
        e.preventDefault();
        if (Object.values(draft).some(v=>!v.trim())) return;
        const unchanged=custom && Object.keys(draft).every(k=>draft[k]===custom[k]);
        persist({custom:unchanged?custom:{...draft,attempt:'',submitted:false,hints:[]}});setAuthoring(false);
    };
    const exportCustom=()=>classicalDownload([custom.title,'Source: '+custom.source,'Status: learner-supplied; not independently verified.','','TRANSCRIPTION (as entered)',custom.text,'','MANUAL ANNOTATIONS','Hint 1: '+custom.hint1,'Hint 2: '+custom.hint2,'','INITIAL READING',custom.attempt||'(not yet attempted)'].join('\n'),'classical-passage.txt');
    const toggleHint=i=>persist({hints:data.hints.includes(i)?data.hints.filter(x=>x!==i):[...data.hints,i]});
    const review=view==='classical-review';
    const offlineCheck=useOfflineShellCheck();
    const pins=data.offlineStudyPins||[];
    const saved=!error&&!conflict;
    const toggleOfflinePin=pin=>{if(!saved)return;const items=current.current.offlineStudyPins||[];persist({offlineStudyPins:items.some(p=>offlinePinKey(p)===offlinePinKey(pin))?items.filter(p=>offlinePinKey(p)!==offlinePinKey(pin)):[...items,pin]});};
    const openOfflinePin=pin=>{setPinVisit(n=>n+1);setLibraryTarget(pin.id);if(['guided','custom'].includes(pin.kind)){setPanel('main');if(review)navigate('classical-reader');}else{setPanel(pin.kind);}};
    return <OfflineStudyContext.Provider value={{data,pins,saved,toggle:toggleOfflinePin,open:openOfflinePin,...offlineCheck}}><main className="classical-workspace" aria-label={review?'Classical review':'Classical Desk'} style={{width:'100%',maxWidth:panel==='scholar'?1320:850,margin:'0 auto',padding:'clamp(12px, 4vw, 32px)',overflowWrap:'anywhere',lineHeight:1.6}}>
        <div style={{display:'flex',flexWrap:'wrap',gap:8,marginBottom:16}}>
            <ClassicalButton onClick={()=>navigate(review?'pain':'reader')}>{review?'Back to Mandarin PAIN':'Back to Mandarin reader'}</ClassicalButton>
            <ClassicalButton onClick={()=>navigate(review?'classical-reader':'classical-review')}>{review?'Open Classical Desk':'Open Classical review in PAIN'}</ClassicalButton>
        </div>
        <h1 className="font-heading" style={{color:'#f5f5f4',fontSize:30,margin:'0 0 6px'}}>{review?'PAIN · Classical review':'Athenaeum · Classical Desk'}</h1>
        <p style={{color:'#a8a29e'}}>Contextual Chinese grammar preview · Separate test archive · Back up personal notes</p>
        {error && <p role="alert" style={{color:'#fca5a5'}}>{error}</p>}
        {conflict&&<div style={{...classicalCard,padding:12}}><ClassicalButton onClick={()=>classicalDownload(JSON.stringify(archiveEnvelope(current.current),null,2),'athenaeum-classical-unsaved.json')}>Download on-screen archive</ClassicalButton> <ClassicalButton onClick={()=>{if(window.confirm('Reload the saved archive? On-screen changes not backed up will be lost.'))window.location.reload();}}>Reload saved archive</ClassicalButton></div>}
        <button type="button" className="classical-skip" onClick={focusWorkspace}>Skip to workspace content</button>
        <ClassicalNav review={review} panel={panel} compact={readingPrefs(data).compact} onSelect={id=>{setLibraryTarget('');setPanel(id);}}/>
        <OfflineStudyShortcuts/>
        <div ref={workspaceContent} tabIndex={-1} role="region" aria-label="Selected workspace content" className="classical-content">

        {panel==='release'?<ClassicalRelease/>:panel==='languages'?<LanguageRoadmap/>:panel==='packs'?<PackManager data={data} persist={persist}/>:panel==='lookupStudy'?<LookupReviewDesk data={data} persist={persist}/>:panel==='help'?<ClassicalHelp/>:panel==='archive'?<ArchiveDesk data={data} persist={persist} onRestore={restoreArchive}/>:panel==='scholar'?<ScholarReader key={libraryTarget+':'+pinVisit} initialSelected={libraryTarget} data={data} persist={persist} onNavigate={(id,target='')=>{if(id==='transfer'){setLibraryTarget('');setPanel('main');navigate('classical-review');}else{setLibraryTarget(target);setPanel(id);}}}/>:panel==='historicalReference'?<HistoricalReferenceDesk data={data} persist={persist}/>:panel==='research'?<ResearchApparatus data={data} persist={persist}/>:panel==='vocabReview'?<HistoricalVocabReview data={data} persist={persist}/>:panel==='corpus'?<ExtendedReading key={libraryTarget+':'+pinVisit} data={data} persist={persist} initialSelected={libraryTarget}/>:panel==='adaptive'?<AdaptiveStudy data={data} persist={persist} onNavigate={(id,target='')=>{setLibraryTarget(target);setPanel(id);}}/>:panel==='curriculum'?<CurriculumDesk data={data} persist={persist}/>:panel==='personal'?<PersonalDossierDesk key={libraryTarget+':'+pinVisit} initialSelected={libraryTarget} data={data} persist={persist}/>:panel==='references'?<ReferenceStudyDesk data={data} persist={persist}/>:panel==='philology'?<PhilologicalWorkbench data={data} persist={persist}/>:panel==='dossier'?<ClassicalDossier key={pinVisit} data={data} persist={persist}/>: (panel==='library'||panel==='schedule')?<ClassicalLibrary key={panel+libraryTarget+':'+pinVisit} data={data} persist={persist} mode={panel} initialSelected={libraryTarget}/>:panel!=='main'?<ClassicalFoundations key={panel} data={data} persist={persist} mode={panel}/>:review?(!data.saved?<section style={classicalCard}><p>No construction saved yet. Read the guided passage and select “Save this for another text”.</p></section>:
            <section style={classicalCard}>
                <h2>{data.saved.feedback?'Review feedback':'Unseen passage · cold reading'}</h2>
                <p>Interpret the passage in your own words. Explain the relation between its clauses and who is acting. No hints are shown before your attempt.</p>
                <ClassicalChinese>{classicalTransfer.text}</ClassicalChinese>
                <label>Your review attempt<textarea aria-label="Your review attempt" style={classicalField} rows={4} value={data.saved.attempt} readOnly={data.saved.feedback} onChange={e=>persist({saved:{...data.saved,attempt:e.target.value}})}/></label>
                {!data.saved.feedback && <ClassicalButton disabled={!data.saved.attempt.trim()} onClick={()=>persist({saved:{...data.saved,feedback:true,reviewedAt:new Date().toISOString()}})}>Reveal feedback</ClassicalButton>}
                {data.saved.feedback && <div aria-label="Transfer feedback" style={{marginTop:18}}>
                    <h3>Editorial reading and comparison</h3><ClassicalChinese>{classicalTransfer.punctuation}</ClassicalChinese>
                    <p>{classicalTransfer.translation}</p><p>{classicalTransfer.feedback}</p>
                    <p><strong>Original construction: </strong>{classicalGuided.construction}</p>
                    <ClassicalChinese>{classicalGuided.text}</ClassicalChinese>
                    <p><strong>Your saved difficulty: </strong>{data.saved.note}</p>
                    <p><strong>Your first reading: </strong>{data.attempt}</p>
                    <p>{classicalTransfer.context}</p><ClassicalSource passage={classicalTransfer}/><ClassicalSource passage={classicalGuided}/>
                    <p role="status">Review completed (not scored automatically).</p>
                </div>}
            </section>):<>
            <section style={classicalCard}>
                <h2>{classicalGuided.title}</h2><p>{classicalGuided.context}</p>
                <ClassicalChinese>{classicalGuided.text}</ClassicalChinese>
                <OfflineStudyControl kind="guided" id="guided"/>
                <p style={{fontSize:14}}>Excerpt ends mid-argument; editorial punctuation withheld. The source link contains the full text and may reveal answers.</p>
                <ClassicalSource passage={classicalGuided}/>
                <label>Your initial reading<textarea aria-label="Your initial reading" rows={4} style={classicalField} value={data.attempt} readOnly={data.submitted} onChange={e=>persist({attempt:e.target.value})}/></label>
                {!data.submitted?<ClassicalButton disabled={!data.attempt.trim()} onClick={()=>persist({submitted:true})}>Record unaided reading</ClassicalButton>:<>
                    <p role="status">Initial reading recorded. Reveal any layer in any order.</p>
                    {['Editorial punctuation / clause breaks','Grammar and omitted subjects','Modern Mandarin paraphrase and translation'].map((label,i)=><div key={label} style={{marginTop:12}}>
                        <ClassicalButton aria-expanded={data.hints.includes(i)} onClick={()=>toggleHint(i)}>{data.hints.includes(i)?'Hide ':'Reveal '}{label}</ClassicalButton>
                        {data.hints.includes(i) && <div style={{padding:'8px 0'}}>
                            {i===0 && <ClassicalChinese>{classicalGuided.punctuation}</ClassicalChinese>}
                            {i===1 && <p>{classicalGuided.grammar}</p>}
                            {i===2 && <><p lang="zh-Hant" style={{fontSize:21}}>{classicalGuided.modern}</p><p>{classicalGuided.translation}</p><ClassicalButton onClick={playModern}>Play modern Mandarin paraphrase</ClassicalButton>{audioStatus && <p role="status">{audioStatus}</p>}</>}
                        </div>}
                    </div>)}
                    <div style={{marginTop:22,borderTop:'1px solid #44403c',paddingTop:16}}>
                        <h3>Save this for another text</h3><p>Selected clause: <span lang="zh-Hant">{classicalGuided.text}</span></p><p>Construction: {classicalGuided.construction}</p>
                        <label>What tripped you up?<textarea aria-label="What tripped you up?" value={note} rows={2} style={classicalField} onChange={e=>setNote(e.target.value)}/></label>
                        <ClassicalButton disabled={!note.trim()} onClick={()=>persist({saved:{attempt:'',feedback:false,...data.saved,note:note.trim(),construction:classicalGuided.construction,sourceId:'justice-1907',transferId:'cangue-reform'}})}>Save this for another text</ClassicalButton>
                        {data.saved && <p role="status">Saved for Classical review in PAIN. {data.saved.feedback?'Review completed.':'An unseen passage is ready.'}</p>}
                    </div>
                    <section style={{marginTop:24,borderTop:'1px solid #44403c',paddingTop:14}}>
                        <h3>Wrong-turn replay</h3><p>Your first reading remains unchanged. Reconsider which words introduce the condition and its consequence, and who performs the action.</p>
                        <label>Revised guided interpretation<textarea aria-label="Revised guided interpretation" rows={3} style={classicalField} value={data.revision||''} onChange={e=>persist({revision:e.target.value})}/></label>
                    </section>
                    <ClassicalFoundations data={data} persist={persist} mode="selection"/>
                </>}
            </section>
            <section style={classicalCard}>
                <h2>Your own passage</h2>
                {!authoring && <ClassicalButton onClick={startAuthoring}>{custom?'Edit passage and annotations':'Paste a passage'}</ClassicalButton>}
                {authoring && <form onSubmit={saveCustom} style={{marginTop:12}}>
                    {[['title','Title',false],['source','Source link or note',false],['text','Transcription (preserved as entered)',true],['hint1','Manual hint 1',true],['hint2','Manual hint 2',true]].map(([key,label,multiline])=><label key={key} style={{display:'block',marginBottom:12}}>{label}
                        {multiline?<textarea required aria-label={label} rows={key==='text'?5:2} style={classicalField} value={draft[key]} onChange={e=>setDraft({...draft,[key]:e.target.value})}/>:<input required aria-label={label} style={classicalField} value={draft[key]} onChange={e=>setDraft({...draft,[key]:e.target.value})}/>}
                    </label>)}
                    {custom && <p>Editing the passage or annotations resets its personal reading attempt.</p>}
                    <div style={{display:'flex',flexWrap:'wrap',gap:8}}><button type="submit" style={classicalBtn}>Save passage</button><ClassicalButton onClick={()=>setAuthoring(false)}>Cancel</ClassicalButton></div>
                </form>}
                {custom && !authoring && <>
                    <h3>{custom.title}</h3><p>Source: {custom.source} · Learner-supplied, not independently verified</p>
                    <ClassicalChinese>{custom.text}</ClassicalChinese>
                     <OfflineStudyControl kind="custom" id="custom"/>
                    <label>Your passage reading<textarea aria-label="Your passage reading" style={classicalField} rows={3} readOnly={custom.submitted} value={custom.attempt} onChange={e=>persist({custom:{...custom,attempt:e.target.value}})}/></label>
                    {!custom.submitted?<ClassicalButton disabled={!custom.attempt.trim()} onClick={()=>persist({custom:{...custom,submitted:true}})}>Record passage reading</ClassicalButton>:
                    [1,2].map(i=><div key={i} style={{marginTop:8}}><ClassicalButton aria-expanded={custom.hints.includes(i)} onClick={()=>persist({custom:{...custom,hints:custom.hints.includes(i)?custom.hints.filter(x=>x!==i):[...custom.hints,i]}})}>{custom.hints.includes(i)?'Hide':'Reveal'} manual hint {i}</ClassicalButton>{custom.hints.includes(i) && <p style={{whiteSpace:'pre-wrap'}}>{custom['hint'+i]}</p>}</div>)}
                    <div style={{marginTop:12}}><ClassicalButton onClick={exportCustom}>Export passage and notes (.txt)</ClassicalButton></div>
                </>}
            </section>
        </>}
        {error && <ClassicalButton onClick={()=>classicalDownload(JSON.stringify(data,null,2),'classical-recovery.json')}>Export Classical recovery notes</ClassicalButton>}
    </div>
        </main></OfflineStudyContext.Provider>;
};

const App = () => {
  // --- UNIFIED STATE ---
  const [user, setUser] = useState(null);
  const [currentAppView, setCurrentAppView] = useState('reader');
  const [showGrammarIndex,setShowGrammarIndex]=useState(false);
  useEffect(()=>setShowGrammarIndex(false),[currentAppView]); 
  const [isProcessing, setIsProcessing] = useState(false);
  const [loading, setLoading] = useState(true);
  const [localReady, setLocalReady] = useState(false);
  const [showOnboarding, setShowOnboarding] = useState(() => localStorage.getItem(`${LOCAL_STORE_KEY}-onboarded`) !== 'true');

  // --- READER STATE (Hemisphere L) ---
  const [script, setScript] = useState('SC');
  const [mode, setMode] = useState('bilingual');
  const [syntaxMode, setSyntaxMode] = useState(false);
  const [selection, setSelection] = useState(null);
  const [readerPanelOpen, setReaderPanelOpen] = useState(false);
  const lookupReturnFocus=useRef(null);
  const [userDict, setUserDict] = useState({});
  const [conversionCodex, setConversionCodex] = useState({});
  const [library, setLibrary] = useState([]);
  const [activeManuscriptId, setActiveManuscriptId] = useState(null);
  
  // Analytics & Core State
  const [activityData, setActivityData] = useState([]);
  const [showStatsModal, setShowStatsModal] = useState(false);
  const [showManualModal, setShowManualModal] = useState(false);
  const [statsFilter, setStatsFilter] = useState('1M'); // Default to 1 Month

  // Reader Modals
  const [showPasteModal, setShowPasteModal] = useState(false);
  const [showLexiconModal, setShowLexiconModal] = useState(false);
  const [showHarvestModal, setShowHarvestModal] = useState(false);
  const [harvestedWords, setHarvestedWords] = useState([]);
  const [ingestTab, setIngestTab] = useState('standard');
  const [pasteContent, setPasteContent] = useState('');
  const [manuscriptPreview, setManuscriptPreview] = useState(null);
  const [alignSource, setAlignSource] = useState('');
  const [alignTarget, setAlignTarget] = useState('');
  const [importTitle, setImportTitle] = useState('');
  const [selectedGlossaryTerms, setSelectedGlossaryTerms] = useState(new Set());
  const [lexiconSearch, setLexiconSearch] = useState('');
  const [lexiconCategory, setLexiconCategory] = useState('All');
  const [recentHarvests, setRecentHarvests] = useState([]);
  const [segmentationOverrides, setSegmentationOverrides] = useState({});
  const [segmentAnnotations, setSegmentAnnotations] = useState({});
  const [segmentationDraft, setSegmentationDraft] = useState('');
  const [annotationDraft, setAnnotationDraft] = useState('');
  const [showSentenceStudy, setShowSentenceStudy] = useState(false);
  const [sentenceIndex, setSentenceIndex] = useState(0);
  const [sentenceFlipped, setSentenceFlipped] = useState(false);

  // --- PAIN STATE (Hemisphere R) ---
  const [cards, setCards] = useState([]);
  const [currentCardIndex, setCurrentCardIndex] = useState(0);
  const [isFlipped, setIsFlipped] = useState(false);
  const [selectedCategory, setSelectedCategory] = useState('All');
  const [isSpeaking, setIsSpeaking] = useState(false);
  const [autoPlayAudio, setAutoPlayAudio] = useState(false);
  const [voiceSettings, setVoiceSettings] = useState(() => {
      try { return JSON.parse(localStorage.getItem(`${LOCAL_STORE_KEY}-voice`) || '{"voiceURI":"","rate":0.8}'); }
      catch { return { voiceURI: '', rate: 0.8 }; }
  });
  const [availableVoices, setAvailableVoices] = useState([]);
  const [painMode, setPainMode] = useState('recurring');
  const [reviewMode, setReviewMode] = useState('due');
  const [isReviewSession, setIsReviewSession] = useState(false);
  const [showCardBrowser, setShowCardBrowser] = useState(false);
  const [cardSearch, setCardSearch] = useState('');
  const [cardFilter, setCardFilter] = useState('due');
  const [selectedCardIds, setSelectedCardIds] = useState(new Set());
  const [editingCard, setEditingCard] = useState(null);
  const [sessionReport, setSessionReport] = useState(null);
  const [showDataAudit, setShowDataAudit] = useState(false);
  const [showRelationGraph, setShowRelationGraph] = useState(false);
  const [showSyncSettings, setShowSyncSettings] = useState(false);
  const [cloudConfigDraft, setCloudConfigDraft] = useState(() => {
      try { return localStorage.getItem(CLOUD_CONFIG_STORE_KEY) || JSON.stringify(firebaseConfig || {}, null, 2); }
      catch { return JSON.stringify(firebaseConfig || {}, null, 2); }
  });
  const [syncStatus, setSyncStatus] = useState('');
  const [cloudStateReady, setCloudStateReady] = useState(false);
  const [importProgress, setImportProgress] = useState(null);
  
  // Drill Mode State
  const [isDrillMode, setIsDrillMode] = useState(false);
  const [drillQueue, setDrillQueue] = useState([]);
  const [recurringQueue, setRecurringQueue] = useState([]);
  const [isStartingReview, setIsStartingReview] = useState(false);
  const [initialQueueSize, setInitialQueueSize] = useState(0); 
  const [sessionCompleted, setSessionCompleted] = useState(false);
  const [queueStats, setQueueStats] = useState({ flash: 0, mcq: 0, cloze: 0, nuance: 0, register: 0, mono: 0 });
  const [nuanceFeedback, setNuanceFeedback] = useState(null);
  const [mcqFeedback, setMcqFeedback] = useState(null);

  // PAIN Modals & Form
  const [showAddCardModal, setShowAddCardModal] = useState(false);
  const [showPainImportModal, setShowPainImportModal] = useState(false);
  const [newCard, setNewCard] = useState({ hanzi: '', pinyin: '', meaning: '', notes: '', category: 'Harvested Text', tags: '', example: '', example_meaning: '', distractors: '', nuance_tip: '', register: '', definition_cn: '' });
  const [painImportInput, setPainImportInput] = useState('');
  const [painImportError, setPainImportError] = useState('');
  const [painImportPreview, setPainImportPreview] = useState(null);
  const [drillConfig, setDrillConfig] = useState({ limit: 25, scope: 'due', tag: 'All', flash: true, mcq: true, cloze: true, nuance: true, register: true, mono: true });
  const cloudArchiveId = configuredCloudArchiveId || user?.uid || 'local-archive';

  // Refs
  const fileInputRef = useRef(null);
  const tsvInputRef = useRef(null);
  const painFileInputRef = useRef(null);
  const baseKnowledgeInputRef = useRef(null);
  const backupInputRef = useRef(null);
  const isRapidFiringRef = useRef(false);
  const preservedLocalArchiveRef = useRef(readLocalStore());

  // --- GLOBALS & HANDLERS ---
  const toggleScript = useCallback(() => setScript(prev => prev === 'SC' ? 'TC' : 'SC'), []);
  const closeModal = useCallback(() => { setSelection(null); setReaderPanelOpen(false); window.getSelection()?.removeAllRanges(); const target=lookupReturnFocus.current;const closingFocus=document.activeElement;requestAnimationFrame(()=>{if(target?.isConnected&&lookupReturnFocus.current===target&&(document.activeElement===closingFocus||document.activeElement===document.body||document.activeElement===target))target.focus({preventScroll:true});}); }, []);
  useEffect(()=>{if(!readerPanelOpen)return;const closeOnEscape=e=>{if(e.key==='Escape'&&!e.isComposing){e.preventDefault();closeModal();}};window.addEventListener('keydown',closeOnEscape);return()=>window.removeEventListener('keydown',closeOnEscape);},[readerPanelOpen,closeModal]);
  const reportProgress = useCallback((label, current = 0, total = 0, scope = 'global') => {
      setImportProgress({ label, current, total, scope });
      setSyncStatus(total ? `${label}: ${current} / ${total}` : label);
  }, []);
  const clearProgressSoon = useCallback((message = '') => {
      if (message) setSyncStatus(message);
      setTimeout(() => setImportProgress(null), 1200);
  }, []);
  const openPainImportModal = useCallback(() => {
      setPainImportError('');
      setImportProgress(null);
      setSyncStatus('');
      setShowPainImportModal(true);
  }, []);
  const closePainImportModal = useCallback(() => {
      if (isProcessing) {
          setSyncStatus('Import is still running. Wait for the progress counter to finish.');
          return;
      }
      setShowPainImportModal(false);
      setPainImportError('');
      setImportProgress(null);
  }, [isProcessing]);

  useEffect(() => {
      readLocalStoreAsync().then(local => {
          if (local) preservedLocalArchiveRef.current = local;
      });
  }, []);

  useEffect(() => {
      if (!window.speechSynthesis) return;
      const loadVoices = () => setAvailableVoices(window.speechSynthesis.getVoices().filter(voice => voice.lang?.toLowerCase().startsWith('zh')));
      loadVoices();
      window.speechSynthesis.onvoiceschanged = loadVoices;
      return () => { window.speechSynthesis.onvoiceschanged = null; };
  }, []);

  useEffect(() => {
      localStorage.setItem(`${LOCAL_STORE_KEY}-voice`, JSON.stringify(voiceSettings));
  }, [voiceSettings]);

  // --- FIREBASE LIFECYCLE ---
  useEffect(() => {
    const initAuth = async () => {
      try {
        if (typeof __initial_auth_token !== 'undefined' && __initial_auth_token) {
          await signInWithCustomToken(auth, __initial_auth_token);
        } else {
          await signInAnonymously(auth);
        }
      } catch (err) {
        console.error("Auth Failure:", err);
        setSyncStatus("Firebase sign-in failed. In Firebase Console, enable Authentication > Sign-in method > Anonymous.");
      }
    };
    initAuth();
    
    const unsubscribe = onAuthStateChanged(auth, async (currentUser) => {
      setUser(currentUser);
      if (!currentUser) {
         const local = await readLocalStoreAsync();
         preservedLocalArchiveRef.current = local;
         setLibrary(local?.library?.length ? local.library : [DEMO_MANUSCRIPT]);
         setCards(local?.cards || []);
         setUserDict(local?.userDict || {});
         setActivityData(local?.activityData || []);
         setConversionCodex(local?.conversionCodex || {});
         setRecentHarvests(local?.recentHarvests || []);
         setSegmentationOverrides(local?.segmentationOverrides || {});
         setSegmentAnnotations(local?.segmentAnnotations || {});
         setLocalReady(true);
         setLoading(false);
      }
    });
    return () => unsubscribe();
  }, []);

  useEffect(() => {
    if (user || !localReady || loading) return;
    const payload = {
        library,
        cards,
        userDict,
        activityData,
        conversionCodex,
        recentHarvests,
        segmentationOverrides,
        segmentAnnotations
    };
    const timer = setTimeout(() => {
        writeLocalStoreAsync(payload).then((ok) => {
            if (!ok) setSyncStatus("Local storage is full. Data is still on screen; enable cloud sync or export a backup before closing.");
        });
    }, 350);
    return () => clearTimeout(timer);
  }, [user, localReady, loading, library, cards, userDict, activityData, conversionCodex, recentHarvests, segmentationOverrides, segmentAnnotations]);

  useEffect(() => {
    if (!user) return;
    setCloudStateReady(false);

    // Stream Manuscripts
    const msRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'manuscripts');
    const handleCloudStreamError = (err) => {
        console.error("Cloud stream failed:", err);
        setSyncStatus("Cloud connection failed. Check Firestore Database is created and its security rules allow signed-in users.");
        setLoading(false);
    };

    const unsubMs = onSnapshot(msRef, (snap) => {
        const msArr = assembleCloudManuscripts(snap.docs);
        msArr.sort((a, b) => new Date(b.date) - new Date(a.date));
        setLibrary(msArr);
    }, handleCloudStreamError);

    // Stream Reader Dictionary (Lexicon)
    const dictRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'dictionary');
    const unsubDict = onSnapshot(dictRef, (snap) => {
        const dictMap = {};
        snap.forEach(doc => { dictMap[doc.id] = doc.data(); });
        setUserDict(dictMap);
    }, handleCloudStreamError);

    // Stream PAIN Vocabulary (Flashcards)
    const vocabRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary');
    const unsubVocab = onSnapshot(vocabRef, (snap) => {
        const fetchedCards = snap.docs.map(doc => ({ id: doc.id, ...doc.data() }));
        setCards(fetchedCards);
        setLoading(false);
    }, handleCloudStreamError);

    // Stream Activity Log (Stats)
    const activityRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'activity');
    const unsubActivity = onSnapshot(activityRef, (snap) => {
        const arr = [];
        snap.forEach(doc => arr.push(doc.data()));
        setActivityData(arr);
    }, handleCloudStreamError);

    const appStateRef = doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'appState', 'current');
    const unsubAppState = onSnapshot(appStateRef, (snap) => {
        const state = snap.exists?.() ? snap.data() : {};
        setConversionCodex(state.conversionCodex || {});
        setRecentHarvests(state.recentHarvests || []);
        setSegmentationOverrides(state.segmentationOverrides || {});
        setSegmentAnnotations(state.segmentAnnotations || {});
        if (state.script === 'SC' || state.script === 'TC') setScript(state.script);
        if (state.mode === 'bilingual' || state.mode === 'monolingual') setMode(state.mode);
        setCloudStateReady(true);
    }, handleCloudStreamError);

    return () => { unsubMs(); unsubDict(); unsubVocab(); unsubActivity(); unsubAppState(); };
  }, [user]);

  useEffect(() => {
    if (!user || !cloudStateReady) return;
    const timer = setTimeout(() => {
        const appStateRef = doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'appState', 'current');
        setDoc(appStateRef, {
            conversionCodex,
            recentHarvests,
            segmentationOverrides,
            segmentAnnotations,
            script,
            mode,
            updatedAt: new Date().toISOString()
        }, { merge: true }).catch(err => {
            console.error("Cloud app state sync failed:", err);
            setSyncStatus("Text settings sync failed. Check Firestore rules.");
        });
    }, 500);
    return () => clearTimeout(timer);
  }, [user, cloudStateReady, conversionCodex, recentHarvests, segmentationOverrides, segmentAnnotations, script, mode]);

  // Derive Active Data
  const activeManuscript = library.find(m => m.id === activeManuscriptId) || null;
  const data = activeManuscript ? activeManuscript.content : [];

  // ==========================================
  // === ACTIVITY SURVEILLANCE MATRIX ===
  // ==========================================
  const trackActivity = useCallback((fields) => {
      const dateStr = new Date().toISOString().split('T')[0];
      if (!user) {
          setActivityData(prev => {
              const existing = prev.find(item => item.date === dateStr) || { date: dateStr };
              const nextItem = { ...existing };
              Object.entries(fields).forEach(([key, val]) => { nextItem[key] = (nextItem[key] || 0) + val; });
              return [...prev.filter(item => item.date !== dateStr), nextItem];
          });
          return;
      }
      
      const docRef = doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'activity', dateStr);
      
      const updates = { date: dateStr };
      for (const [key, val] of Object.entries(fields)) {
          updates[key] = increment(val);
      }
      
      setDoc(docRef, updates, { merge: true }).catch(err => console.error("Surveillance metric drop:", err));
  }, [user]);

  // ==========================================
  // === ORTHOGRAPHIC CONVERSION ENGINE =======
  // ==========================================
  const contextConvert = useCallback((text) => {
      if (!text) return "";
      let result = ""; let i = 0;
      while (i < text.length) {
          let matched = false;
          for (let len = 6; len > 1; len--) {
              if (i + len <= text.length) {
                  const sub = text.substring(i, i + len);
                  if (conversionCodex[sub]) { result += conversionCodex[sub]; i += len; matched = true; break; }
              }
          }
          if (!matched) { result += FALLBACK_SC_TC_MAP[text[i]] || text[i]; i++; }
      }
      return result;
  }, [conversionCodex]);

  const convertToSC = useCallback((text) => {
      if (!text) return "";
      let result = ""; let i = 0;
      const invertedCodex = {};
      Object.entries(conversionCodex).forEach(([sc, tc]) => invertedCodex[tc] = sc);

      while (i < text.length) {
          let matched = false;
          for (let len = 6; len > 1; len--) {
              if (i + len <= text.length) {
                  const sub = text.substring(i, i + len);
                  if (invertedCodex[sub]) { result += invertedCodex[sub]; i += len; matched = true; break; }
              }
          }
          if (!matched) { result += FALLBACK_TC_SC_MAP[text[i]] || text[i]; i++; }
      }
      return result;
  }, [conversionCodex]);

  // ==========================================
  // === THE BRIDGE: INJECT INTO PAIN ENGINE ===
  // ==========================================
  const injectIntoPAIN = async (term, dictData, contextSentence = '', contextTranslation = '') => {
      setIsProcessing(true);
      try {
          const exists = cards.find(c => c.hanzi === term);
          if (exists) {
              if(!window.confirm(`"${term}" already exists in the PAIN engine. Inject anyway?`)) {
                  setIsProcessing(false);
                  return;
              }
          }

          const newVocabCard = {
              hanzi: term,
              pinyin: dictData?.pinyin || '',
              meaning: dictData?.def || dictData?.meaning || '',
              category: dictData?.category || (activeManuscript ? activeManuscript.category : 'Harvested Text'),
              notes: dictData?.notes || '',
              example: contextSentence || dictData?.example || '',
              example_meaning: contextTranslation || dictData?.example_meaning || '',
              distractors: dictData?.distractors || '',
              nuance_tip: dictData?.nuance_tip || '',
              register: dictData?.register || '',
              definition_cn: dictData?.definition_cn || '',
              ...createStats()
          };
          
          if (user) {
              await addDoc(collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary'), newVocabCard);
          } else {
              setCards(prev => [{ ...newVocabCard, id: makeId('card') }, ...prev]);
          }
          setRecentHarvests(prev => [{ term, meaning: newVocabCard.meaning, source: activeManuscript?.title || 'Manual lookup' }, ...prev.filter(item => item.term !== term)].slice(0, 8));
          trackActivity({ injections: 1 });
      } catch (err) {
          console.error("Injection failed:", err);
          alert("Failed to inject term into the neural schema.");
      } finally {
          setIsProcessing(false);
      }
  };


  // ==========================================
  // === READER LOGIC (Hemisphere L) ========
  // ==========================================

  const saveManuscript = async (manuscript) => {
      if (!user) {
          setLibrary(prev => [manuscript, ...prev.filter(item => item.id !== manuscript.id)]);
          return;
      }
      try {
          const msRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'manuscripts');
          const { meta, chunks } = splitManuscriptForCloud(manuscript);
          await withCloudTimeout(setDoc(doc(msRef, manuscript.id), meta), 'Text metadata upload');
          for (let i = 0; i < chunks.length; i += CLOUD_BATCH_SIZE) {
              const batch = writeBatch(db);
              chunks.slice(i, i + CLOUD_BATCH_SIZE).forEach(chunk => batch.set(doc(msRef, chunk.id), chunk));
              await withCloudTimeout(batch.commit(), 'Text chunk upload');
              reportProgress('Uploading text chunks', Math.min(i + CLOUD_BATCH_SIZE, chunks.length), chunks.length);
          }
      } catch (err) {
          console.error("Failed to commit manuscript:", err);
          setSyncStatus("Text upload failed. The text may be too large or Firestore rules may be blocking it.");
          throw err;
      }
  };

  const deleteManuscript = async (id, e) => {
      e.stopPropagation();
      if (!window.confirm("Purge this text from existence?")) return;
      if (!user) {
          setLibrary(prev => prev.filter(item => item.id !== id));
          if (activeManuscriptId === id) setActiveManuscriptId(null);
          return;
      }
      try {
          const msRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'manuscripts');
          const snapshot = await getDocs(msRef);
          const batch = writeBatch(db);
          snapshot.docs
              .filter(snapshotDoc => snapshotDoc.id === id || snapshotDoc.id.startsWith(`${id}__chunk__`))
              .forEach(snapshotDoc => batch.delete(doc(msRef, snapshotDoc.id)));
          await batch.commit();
          if (activeManuscriptId === id) setActiveManuscriptId(null);
      } catch (err) { console.error("Purge failed:", err); }
  };

  const saveVocabBatch = async (dictEntries) => {
      setIsProcessing(true);
      const entries = Object.entries(dictEntries);
      reportProgress('Preparing glossary upload', 0, entries.length);
      if (!user) {
          setUserDict(prev => ({ ...prev, ...dictEntries }));
          reportProgress('Glossary stored locally', entries.length, entries.length);
          setIsProcessing(false);
          clearProgressSoon(`Stored ${entries.length} glossary terms locally.`);
          return;
      }
      try {
          for (let i = 0; i < entries.length; i += CLOUD_BATCH_SIZE) {
              const batch = writeBatch(db);
              const chunk = entries.slice(i, i + CLOUD_BATCH_SIZE);
              chunk.forEach(([term, data]) => {
                  const safeId = term.replace(/\//g, '_');
                  const docRef = doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'dictionary', safeId);
                  batch.set(docRef, data);
              });
              await withCloudTimeout(batch.commit(), 'Glossary upload');
              reportProgress('Uploading glossary terms', Math.min(i + chunk.length, entries.length), entries.length);
          }
          clearProgressSoon(`Uploaded ${entries.length} glossary terms.`);
      } catch (err) {
          console.error("Vocab ingestion failed:", err);
          setSyncStatus("Glossary upload failed. Check connection and Firestore rules.");
      } finally { setIsProcessing(false); }
  };

  const deleteVocabTerm = async (term) => {
      if (!user) {
          setUserDict(prev => {
              const next = { ...prev };
              delete next[term];
              return next;
          });
          setSelectedGlossaryTerms(prev => {
              const next = new Set(prev);
              next.delete(term);
              return next;
          });
          return;
      }
      try { await deleteDoc(doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'dictionary', term.replace(/\//g, '_'))); } 
      catch (err) { console.error("Failed to delete term:", err); }
  };

  const handleBulkInject = async () => {
      if (selectedGlossaryTerms.size === 0) return;
      setIsProcessing(true);
      
      const termsArray = Array.from(selectedGlossaryTerms);
      const collRef = user ? collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary') : null;
      
      let count = 0;
      try {
          for (let i = 0; i < termsArray.length; i += 500) {
              const batch = writeBatch(db);
              const chunk = termsArray.slice(i, i + 500);
              chunk.forEach(term => {
                  const dictData = userDict[term];
                  if(dictData && !cards.find(c => c.hanzi === term)) {
                      const item = {
                          ...dictData,
                          ...createStats()
                      };
                      if (user) batch.set(doc(collRef), item);
                      else setCards(prev => [{ ...item, id: makeId('card') }, ...prev]);
                      count++;
                  }
              });
              if (user) await batch.commit();
          }
          if(count > 0) {
              alert(`Successfully injected ${count} terms into the PAIN Engine.`);
              trackActivity({ injections: count });
          } else {
              alert("Selected terms already exist in the PAIN Engine.");
          }
      } catch(err) {
          console.error(err);
          alert("Injection failed.");
      }
      setSelectedGlossaryTerms(new Set());
      setIsProcessing(false);
  };

  // --- OUT-OF-VOCABULARY (OOV) EXTRACTION ---
  const harvestUnknownWords = () => {
      if (!activeManuscript || typeof Intl === 'undefined' || !('Segmenter' in Intl)) {
          alert("Browser segmentation API not supported or no active manuscript.");
          return;
      }
      
      const segmenter = new Intl.Segmenter('zh-CN', { granularity: 'word' });
      const unknowns = new Set();
      
      data.forEach(segment => {
          const textToSegment = segment.sc; 
          if (!textToSegment) return;
          const iterator = segmenter.segment(textToSegment);
          for (const seg of iterator) {
              const word = seg.segment.trim();
              if (word.length === 0 || /^[\p{P}\p{S}\p{Z}\p{N}a-zA-Z]+$/u.test(word)) continue;
              const inLexicon = !!userDict[word];
              const inPAIN = cards.some(c => c.hanzi === word);
              const inMock = !!MOCK_DICT[word];
              if (!inLexicon && !inPAIN && !inMock) unknowns.add(word);
          }
      });
      
      setHarvestedWords(Array.from(unknowns));
      setShowHarvestModal(true);
  };

  const copyHarvestToClipboard = () => {
      const textToCopy = harvestedWords.join('\n');
      const textarea = document.createElement('textarea');
      textarea.value = textToCopy;
      document.body.appendChild(textarea);
      textarea.select();
      try {
          document.execCommand('copy');
          alert('Lexical voids copied to clipboard. Feed them to the Orion Protocol.');
      } catch (err) {
          alert('System interference. Please copy the text manually from the text area.');
      }
      document.body.removeChild(textarea);
  };

  const injectHarvestedWords = async () => {
      if (harvestedWords.length === 0) return;
      setIsProcessing(true);
      try {
          const newCards = harvestedWords
              .filter(term => !cards.some(card => card.hanzi === term))
              .map(term => ({
                  id: makeId('card'),
                  hanzi: term,
                  term,
                  pinyin: '',
                  meaning: 'Define this harvested term.',
                  category: activeManuscript?.category || 'Harvested Text',
                  notes: `Harvested from ${activeManuscript?.title || 'reader'}`,
                  example: activeManuscript?.content?.find(seg => seg.sc?.includes(term))?.sc || '',
                  example_meaning: activeManuscript?.content?.find(seg => seg.sc?.includes(term))?.en || '',
                  distractors: '',
                  nuance_tip: '',
                  register: '',
                  definition_cn: '',
                  ...createStats()
              }));
          if (newCards.length === 0) return alert("Harvested terms are already in the PAIN Engine.");
          if (user) {
              const collRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary');
              const batch = writeBatch(db);
              newCards.forEach(card => batch.set(doc(collRef), card));
              await batch.commit();
          } else {
              setCards(prev => [...newCards, ...prev]);
          }
          setRecentHarvests(prev => [...newCards.map(card => ({ term: card.hanzi, meaning: card.meaning, source: activeManuscript?.title || 'Reader' })), ...prev].slice(0, 8));
          trackActivity({ injections: newCards.length });
          setShowHarvestModal(false);
      } catch (err) {
          console.error(err);
          alert("Harvest injection failed.");
      } finally {
          setIsProcessing(false);
      }
  };

  const handleTextMouseUp = (segmentId) => {
    lookupReturnFocus.current=document.activeElement;
    const sel = window.getSelection();
    if (!sel || sel.isCollapsed) return;
    let text = sel.toString().trim();
    if (script === 'TC') text = convertToSC(text);
    if (text.length > 0) {
        const segmentSource=data.find(s=>s.id===segmentId)?.sc||'';
        const range=sel.getRangeAt(0),first=(range.startContainer.nodeType===3?range.startContainer.parentElement:range.startContainer)?.closest?.('[data-source-start]'),last=(range.endContainer.nodeType===3?range.endContainer.parentElement:range.endContainer)?.closest?.('[data-source-end]');
        const start=first?.dataset.segmentId===segmentId?Number(first.dataset.sourceStart)+(first.textContent.length===Number(first.dataset.sourceEnd)-Number(first.dataset.sourceStart)&&range.startContainer.nodeType===3?range.startOffset:0):undefined,end=last?.dataset.segmentId===segmentId?Number(last.dataset.sourceStart)+(last.textContent.length===Number(last.dataset.sourceEnd)-Number(last.dataset.sourceStart)&&range.endContainer.nodeType===3?range.endOffset:Number(last.dataset.sourceEnd)-Number(last.dataset.sourceStart)):undefined;
        setSelection(Number.isInteger(start)&&Number.isInteger(end)&&end>start?{text:segmentSource.slice(start,end),segmentId,start,end}:{text,segmentId});
        const segment = data.find(s => s.id === segmentId);
        const defaultSegments = segmentationOverrides[segmentId] || (segment?.sc ? Array.from(new Intl.Segmenter('zh-CN', { granularity: 'word' }).segment(segment.sc)).map(s => s.segment) : []);
        setSegmentationDraft(defaultSegments.join(' '));
        setAnnotationDraft(segmentAnnotations[segmentId] || '');
        setReaderPanelOpen(true);
        setSelection(prev=>prev?{...prev,grammar:true}:prev);
        trackActivity({ lookups: 1 });
    }
  };

  const handleCharClick = (char, segmentId, start, keyboard=false) => {
    lookupReturnFocus.current=Array.from(document.querySelectorAll('[data-segment-id][data-source-start]')).find(n=>n.dataset.segmentId===segmentId&&Number(n.dataset.sourceStart)===start)||document.activeElement;
    const sel = window.getSelection();
    if (sel && !sel.isCollapsed) {if(!keyboard)return;sel.removeAllRanges();}
    if (/[，。！？；：、「」『』]/.test(char)) return;
    let logicalChar = char;
    setSelection({ text: logicalChar, segmentId, start, end:Number.isInteger(start)?start+char.length:undefined,grammar:false });
    const segment = data.find(s => s.id === segmentId);
    const defaultSegments = segmentationOverrides[segmentId] || (segment?.sc ? Array.from(new Intl.Segmenter('zh-CN', { granularity: 'word' }).segment(segment.sc)).map(s => s.segment) : []);
    setSegmentationDraft(defaultSegments.join(' '));
    setAnnotationDraft(segmentAnnotations[segmentId] || '');
    setReaderPanelOpen(true);
    trackActivity({ lookups: 1 });
  };

  const handleSpeak = useCallback((text, e) => {
      if (e) e.stopPropagation();
      if (!text || !window.speechSynthesis) return;
      if (isRapidFiringRef.current) return; // Prevent thread choking during rapid drill
      
      if (window.speechSynthesis.paused) window.speechSynthesis.resume();
      window.speechSynthesis.cancel();
      const utterance = new SpeechSynthesisUtterance(text);
      utterance.lang = 'zh-CN';
      utterance.rate = Number(voiceSettings.rate) || 0.8;
      const chosenVoice = availableVoices.find(voice => voice.voiceURI === voiceSettings.voiceURI);
      if (chosenVoice) utterance.voice = chosenVoice;
      utterance.onstart = () => setIsSpeaking(true);
      utterance.onend = () => setIsSpeaking(false);
      utterance.onerror = () => setIsSpeaking(false);
      window.speechSynthesis.speak(utterance);
  }, [availableVoices, voiceSettings]);

  const handleReaderFileUpload = (event) => {
    const file = event.target.files?.[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = (e) => {
      const defaultTitle = file.name.replace(/\.[^/.]+$/, "");
      processIngestedText(e.target?.result, file.name.endsWith('.json') ? 'json' : 'text', defaultTitle);
    };
    reader.readAsText(file);
    if (fileInputRef.current) fileInputRef.current.value = '';
  };

  const handleLexiconTSVUpload = (event) => {
    const file = event.target.files?.[0];
    if (!file) return;
    setIsProcessing(true);
    const reader = new FileReader();
    reader.onload = async (e) => {
        const parsedData = parseCSV(e.target?.result);
        const newVocab = {};
        parsedData.forEach(cols => {
            if (cols.length >= 2 && cols[0].trim()) {
                const term = cols[0].trim();
                newVocab[term] = {
                    term: term, hanzi: term,
                    pinyin: cols[1]?.trim() || "",
                    meaning: cols[2]?.trim() || "",
                    category: cols[3]?.trim() || 'Imported Lexicon',
                    notes: cols[4]?.trim() || "",
                    example: cols[5]?.trim() || "",
                    example_meaning: cols[6]?.trim() || "",
                    distractors: cols[7]?.trim() || "",
                    nuance_tip: cols[8]?.trim() || "",
                    register: cols[9]?.trim() || "",
                    definition_cn: cols[10]?.trim() || ""
                };
            }
        });
        await saveVocabBatch(newVocab);
        if (tsvInputRef.current) tsvInputRef.current.value = '';
    };
    reader.readAsText(file);
  };

  const handlePasteSubmit = async () => {
      const title = importTitle.trim() || `Untitled Fragment ${new Date().toLocaleTimeString()}`;
      if (!manuscriptPreview) {
          const lines = ingestTab === 'align'
              ? alignSource.split(/\r?\n/).filter(line => line.trim() !== '')
              : pasteContent.split(/\r?\n/).filter(line => line.trim() !== '');
          setManuscriptPreview({
              title,
              mode: ingestTab === 'align' ? 'Parallel Align' : (lines.some(line => line.includes('\t')) ? 'Bilingual TSV' : 'Monolingual'),
              rows: lines.length,
              samples: lines.slice(0, 4)
          });
          return;
      }
      setIsProcessing(true);
      try {
          if (ingestTab === 'align' && alignSource.trim() && alignTarget.trim()) await processAlignedImport(alignSource, alignTarget, title);
          else if (ingestTab === 'codex' && pasteContent.trim()) processCodexImport(pasteContent);
          else if (pasteContent.trim()) await processIngestedText(pasteContent, 'text', title);
          setPasteContent(''); setAlignSource(''); setAlignTarget(''); setImportTitle(''); setManuscriptPreview(null); setShowPasteModal(false);
      } finally {
          setIsProcessing(false);
      }
  };

  const processCodexImport = (content) => {
      const lines = content.split(/\r?\n/).filter(line => line.trim() !== '');
      const newRules = {};
      lines.forEach(line => {
          const parts = line.split('\t');
          if (parts.length >= 2 && parts[0].trim() && parts[1].trim()) newRules[parts[0].trim()] = parts[1].trim();
      });
      setConversionCodex(prev => ({ ...prev, ...newRules }));
  };

  const processAlignedImport = async (srcText, trgText, title) => {
      reportProgress('Aligning text', 0, 1);
      const srcLines = srcText.split(/\r?\n/).filter(line => line.trim() !== '');
      const trgLines = trgText.split(/\r?\n/).filter(line => line.trim() !== '');
      const alignedData = galeChurchAlign(srcLines, trgLines);
      reportProgress('Saving aligned text', 0, alignedData.length);
      const newSegments = alignedData.map((pair, idx) => ({
          id: `align-${Date.now()}-${idx}`, sc: pair.sc, tc: contextConvert(pair.sc), en: pair.en, pinyin: "", category: 'Lit'
      }));
      const ms = { id: `ms-${Date.now()}`, title, date: new Date().toISOString(), category: 'Lit', content: newSegments };
      await saveManuscript(ms); setActiveManuscriptId(ms.id); setMode('bilingual');
      reportProgress('Text saved', newSegments.length, newSegments.length);
      clearProgressSoon(`Saved text with ${newSegments.length} aligned segments.`);
  };

  const processIngestedText = async (content, type, title) => {
      try {
        reportProgress('Parsing text', 0, 1);
        let newSegments = []; let detectedMode = 'monolingual'; 
        if (type === 'json') {
          const parsed = JSON.parse(content);
          const validContent = Array.isArray(parsed.content) ? parsed.content : (Array.isArray(parsed) ? parsed : null);
          if (validContent) {
            newSegments = validContent.map((item, idx) => {
              const source = item.source || item.sc || "Unknown";
              return {
                id: item.id || `ingest-${Date.now()}-${idx}`, sc: source, tc: item.tc || contextConvert(source),
                en: item.reference || item.en || null, pinyin: item.pinyin || "", category: item.category || 'Lit'
              };
            });
            detectedMode = 'bilingual'; if (parsed.meta?.title) title = parsed.meta.title;
          }
        } else {
          const textLines = content.split(/\r?\n/).filter(line => line.trim() !== '');
          if (textLines.length === 0) throw new Error("No text lines found.");
          reportProgress('Parsing text lines', 0, textLines.length);
          newSegments = textLines.map((line, idx) => {
              const parts = line.split('\t'); const sc = parts[0]?.trim() || "";
              if (parts.length > 1) detectedMode = 'bilingual';
              return {
                  id: `txt-${Date.now()}-${idx}`, sc, tc: parts[1] && parts[1] !== parts[2] ? parts[1].trim() : contextConvert(sc),
                  en: parts.length > 2 ? parts[2].trim() : (parts[1] || null), pinyin: "", category: 'Lit'
              };
          });
        }
        if (newSegments.length === 0) throw new Error("No valid text segments found.");
        reportProgress('Saving text', 0, newSegments.length);
        const ms = { id: `ms-${Date.now()}`, title, date: new Date().toISOString(), category: 'Lit', content: newSegments };
        await saveManuscript(ms); setActiveManuscriptId(ms.id); setMode(detectedMode);
        reportProgress('Text saved', newSegments.length, newSegments.length);
        clearProgressSoon(`Saved text with ${newSegments.length} segments.`);
      } catch (err) {
        console.error("Text ingestion failed:", err);
        setSyncStatus(`Text ingestion failed: ${err.message || 'invalid input'}`);
        alert("Ingestion structurally compromised.");
      }
  };

  const getLookupResult = (term) => {
      if (userDict[term]) return userDict[term];
      if (MOCK_DICT[term]) return MOCK_DICT[term];
      return { pinyin: '...', def: 'Absent from schema.', meaning: 'Absent from schema.' };
  };

  // ==========================================
  // === MASS BASE KNOWLEDGE ASSIMILATION ===
  // ==========================================
  const handleBaseKnowledgeUpload = async (event) => {
    const file = event.target.files?.[0];
    if (!file) return;
    setIsProcessing(true);
    const reader = new FileReader();
    reader.onload = async (e) => {
        try {
            reportProgress('Parsing base data', 0, 1, 'pain-import');
            const parsedData = parseCSV(e.target.result);
            const validData = parsedData.map(cols => {
                if (cols.length < 2 || !cols[0].trim()) return null;
                const term = cols[0].trim();
                return {
                    hanzi: term, term: term,
                    pinyin: cols[1]?.trim() || "",
                    meaning: cols[2]?.trim() || "",
                    category: cols[3]?.trim() || 'Base Knowledge (HSK)',
                    notes: cols[4]?.trim() || "",
                    example: cols[5]?.trim() || "",
                    example_meaning: cols[6]?.trim() || "",
                    distractors: cols[7]?.trim() || "",
                    nuance_tip: cols[8]?.trim() || "",
                    register: cols[9]?.trim() || "",
                    definition_cn: cols[10]?.trim() || "",
                    streak: 0,
                    views_forward: 0, correct_forward: 0, incorrect_forward: 0,
                    views_reverse: 0, correct_reverse: 0, incorrect_reverse: 0,
                    views_cloze: 0, correct_cloze: 0, incorrect_cloze: 0,
                    isMastered: false
                };
            }).filter(Boolean);

            if (validData.length === 0) throw new Error("No valid data found.");
            reportProgress('Parsed base data', validData.length, validData.length, 'pain-import');

            const localReadyData = validData.map(item => ({ ...createStats(), ...item, id: item.id || makeId('card') }));
            const dictMap = {};
            localReadyData.forEach(item => { dictMap[item.hanzi] = item; });
            setCards(prev => [...localReadyData, ...prev]);
            setUserDict(prev => ({ ...prev, ...dictMap }));
            reportProgress(user ? 'Base data ready locally; uploading cloud copy' : 'Saving base data locally', 0, validData.length, 'pain-import');

            if (!user) {
                reportProgress('Base data stored locally', validData.length, validData.length, 'pain-import');
                clearProgressSoon(`Stored ${validData.length} base items locally.`);
                trackActivity({ injections: validData.length });
                setShowPainImportModal(false);
                return;
            }

            const vocabRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary');
            const dictRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'dictionary');
            
            let batches = [];
            let currentBatch = writeBatch(db);
            let opCount = 0;
            let itemsInCurrentBatch = 0;
            let committedItems = 0;

            for (const item of localReadyData) {
                currentBatch.set(doc(vocabRef, item.id), item);
                opCount++;
                itemsInCurrentBatch++;
                
                const safeId = item.hanzi.replace(/\//g, '_');
                currentBatch.set(doc(dictRef, safeId), item);
                opCount++;
                if (itemsInCurrentBatch >= CLOUD_BATCH_SIZE || opCount >= CLOUD_BATCH_SIZE * 2) {
                    batches.push({ batch: currentBatch, itemCount: itemsInCurrentBatch });
                    currentBatch = writeBatch(db);
                    opCount = 0;
                    itemsInCurrentBatch = 0;
                }
            }
            if (opCount > 0) batches.push({ batch: currentBatch, itemCount: itemsInCurrentBatch });

            for (const { batch, itemCount } of batches) {
                reportProgress('Uploading base data', committedItems, validData.length, 'pain-import');
                await withCloudTimeout(batch.commit(), 'Base data upload');
                committedItems = Math.min(validData.length, committedItems + itemCount);
                reportProgress('Uploading base data', committedItems, validData.length, 'pain-import');
            }
            
            clearProgressSoon(`Uploaded ${validData.length} base items.`);
            trackActivity({ injections: validData.length });
            setShowPainImportModal(false);
        } catch(err) {
            console.error(err);
            setPainImportError(`Cloud upload failed: ${err.message || 'unknown error'}. The parsed cards were kept on this device; check Firebase rules/config, then try Push Local Archive.`);
            setSyncStatus(`Base data upload failed: ${err.message || 'unknown error'}`);
        } finally {
            setIsProcessing(false);
            if (baseKnowledgeInputRef.current) baseKnowledgeInputRef.current.value = null;
        }
    };
    reader.readAsText(file);
  };


  // --- PAIN LOGIC (Hemisphere R) ========

  const painImportAnalysis = useMemo(() => {
    if (!painImportInput.trim()) return null;
    try {
        let parsed = [];
        try {
            const json = JSON.parse(painImportInput);
            parsed = Array.isArray(json) ? json.map(item => ({ ...createStats(), ...item, id: item.id || makeId('card') })) : [];
        } catch (err) {
            parsed = parseCSV(painImportInput).map(cols => normalizeVocabRow(cols, 'Imported')).filter(Boolean);
        }
        const existing = new Set(cards.map(card => card.hanzi));
        const seen = new Set();
        const issues = [];
        const valid = [];
        parsed.forEach((item, index) => {
            const rowIssues = [];
            if (!item.hanzi?.trim()) rowIssues.push('Missing Hanzi');
            if (!item.meaning?.trim()) rowIssues.push('Missing meaning');
            if (existing.has(item.hanzi)) rowIssues.push('Already in PAIN');
            if (seen.has(item.hanzi)) rowIssues.push('Duplicate in import');
            seen.add(item.hanzi);
            if (rowIssues.length) issues.push({ index: index + 1, term: item.hanzi || '(blank)', issues: rowIssues });
            else valid.push(item);
        });
        return { valid, issues, total: parsed.length };
    } catch (err) {
        return { valid: [], issues: [{ index: 0, term: 'Import', issues: ['Could not parse data'] }], total: 0 };
    }
  }, [painImportInput, cards]);

  const filteredCards = useMemo(() => {
    let result = cards.filter(card => card.isMastered !== true && isReviewableCard(card));
    if (selectedCategory !== 'All') result = result.filter(card => card.category === selectedCategory);
    return result.length > 0 ? result : [];
  }, [cards, selectedCategory]);

  const dueCards = useMemo(() => {
    const today = todayKey();
    return filteredCards.filter(card => !card.dueDate || card.dueDate <= today);
  }, [filteredCards]);

  const reviewCards = reviewMode === 'due' ? dueCards : filteredCards;
  const activeReviewQueue = isReviewSession && recurringQueue.length > 0 ? recurringQueue : reviewCards;
  const cardTags = useMemo(() => ['All', ...new Set(cards.flatMap(card => Array.isArray(card.tags) ? card.tags : String(card.tags || '').split(',').map(tag => tag.trim()).filter(Boolean)))].sort(), [cards]);

  const lexiconCategories = useMemo(() => ['All', ...new Set(Object.values(userDict).map(item => item.category || 'Uncategorized'))].sort(), [userDict]);

  const filteredLexiconEntries = useMemo(() => {
    const query = lexiconSearch.trim().toLowerCase();
    return Object.entries(userDict).filter(([term, data]) => {
        const matchesQuery = !query || [term, data.pinyin, data.meaning, data.def, data.notes].some(value => String(value || '').toLowerCase().includes(query));
        const matchesCategory = lexiconCategory === 'All' || (data.category || 'Uncategorized') === lexiconCategory;
        return matchesQuery && matchesCategory;
    });
  }, [userDict, lexiconSearch, lexiconCategory]);

  const dashboard = useMemo(() => {
      const reviews = cards.reduce((sum, card) => sum + (card.views_forward || 0) + (card.views_reverse || 0) + (card.views_cloze || 0), 0);
      const correct = cards.reduce((sum, card) => sum + (card.correct_forward || 0) + (card.correct_reverse || 0) + (card.correct_cloze || 0), 0);
      const weak = cards.filter(card => (card.streak || 0) < 0 && !card.isMastered).length;
      const mastered = cards.filter(card => card.isMastered || (card.streak || 0) >= 50).length;
      const newCards = cards.filter(card => ((card.views_forward || 0) + (card.views_reverse || 0) + (card.views_cloze || 0)) === 0).length;
      const due = cards.filter(card => !card.isMastered && (!card.dueDate || card.dueDate <= todayKey())).length;
      return {
          manuscripts: library.length,
          glossary: Object.keys(userDict).length,
          cards: cards.length,
          reviews,
          accuracy: reviews ? Math.round((correct / reviews) * 100) : 0,
          weak,
          mastered,
          newCards,
          due
      };
  }, [cards, library.length, userDict]);

  const browserCards = useMemo(() => {
      const query = cardSearch.trim().toLowerCase();
      return cards.filter(card => {
          const views = (card.views_forward || 0) + (card.views_reverse || 0) + (card.views_cloze || 0);
          const due = !card.dueDate || card.dueDate <= todayKey();
          const filterMatch =
              cardFilter === 'all' ||
              (cardFilter === 'due' && due && !card.isMastered) ||
              (cardFilter === 'weak' && (card.streak || 0) < 0) ||
              (cardFilter === 'new' && views === 0) ||
              (cardFilter === 'mastered' && card.isMastered) ||
              (cardFilter === 'missing' && (!card.pinyin || !card.meaning || !card.example));
          const queryMatch = !query || [card.hanzi, card.pinyin, card.meaning, card.category, card.notes, ...(card.tags || [])].some(value => String(value || '').toLowerCase().includes(query));
          return filterMatch && queryMatch;
      });
  }, [cards, cardSearch, cardFilter]);

  const dataAudit = useMemo(() => ({
      missingPinyin: cards.filter(card => !card.pinyin),
      missingExample: cards.filter(card => !card.example),
      missingDistractors: cards.filter(card => !card.distractors),
      missingDefinition: cards.filter(card => !card.definition_cn),
      missingTags: cards.filter(card => !(card.tags || []).length),
      duplicates: Object.entries(cards.reduce((acc, card) => {
          if (!card.hanzi) return acc;
          acc[card.hanzi] = [...(acc[card.hanzi] || []), card];
          return acc;
      }, {})).filter(([, group]) => group.length > 1)
  }), [cards]);

  useEffect(() => {
    if (currentCardIndex >= activeReviewQueue.length && activeReviewQueue.length > 0) setCurrentCardIndex(0);
  }, [activeReviewQueue.length, currentCardIndex]);

  useEffect(() => {
    if (user || loading || cards.length === 0) return;
    setCards(prev => prev.map(card => ({
        ...createStats(),
        ...card,
        tags: Array.isArray(card.tags) ? card.tags : String(card.tags || '').split(',').map(tag => tag.trim()).filter(Boolean),
        ease: Number(card.ease || 2.5),
        interval: Number(card.interval || 0),
        dueDate: card.dueDate || todayKey(),
        isMastered: Boolean(card.isMastered)
    })));
  }, [user, loading, cards.length]);

  const activePainCard = useMemo(() => {
    if (isDrillMode) {
        if (drillQueue.length === 0) return null;
        const queueItem = drillQueue[0];
        const freshData = cards.find(c => c.id === queueItem.id);
        if (!freshData) return queueItem; 
        return { 
            ...queueItem, ...freshData, _mode: queueItem._mode, _type: queueItem._type, _options: queueItem._options,
            distractors: freshData.distractors || queueItem.distractors, nuance_tip: freshData.nuance_tip || queueItem.nuance_tip
        };
    } else if (isReviewSession) {
        const queueItem = activeReviewQueue[currentCardIndex];
        if (!queueItem) return null;
        const freshData = cards.find(c => c.id === queueItem.id);
        if (!freshData) return queueItem;
        return {
            ...queueItem, ...freshData, _mode: queueItem._mode, _type: queueItem._type, _options: queueItem._options,
            distractors: freshData.distractors || queueItem.distractors, nuance_tip: freshData.nuance_tip || queueItem.nuance_tip
        };
    }
    return null;
  }, [isDrillMode, isReviewSession, drillQueue, cards, activeReviewQueue, currentCardIndex]);
    
  const isReverse = activePainCard?._mode === 'en-zh';
  const isMcq = ['mcq', 'mcq-cloze', 'mcq-nuance', 'mcq-register', 'mcq-def'].includes(activePainCard?._type);
  const isCloze = activePainCard?._type === 'mcq-cloze';
  const isNuance = activePainCard?._type === 'mcq-nuance';
  const isRegister = activePainCard?._type === 'mcq-register';
  const isMonoDef = activePainCard?._type === 'mcq-def';

  const relationGraph = useMemo(() => {
      const base = activePainCard || cards[0];
      if (!base) return [];
      const chars = new Set(String(base.hanzi || '').split(''));
      const tags = new Set(base.tags || []);
      return cards
          .filter(card => card.id !== base.id)
          .map(card => {
              const sharedChars = String(card.hanzi || '').split('').filter(ch => chars.has(ch)).length;
              const sharedTags = (card.tags || []).filter(tag => tags.has(tag)).length;
              const sameCategory = card.category && card.category === base.category ? 1 : 0;
              return { card, score: sharedChars + sharedTags + sameCategory };
          })
          .filter(item => item.score > 0)
          .sort((a, b) => b.score - a.score)
          .slice(0, 12);
  }, [cards, activePainCard]);

  const renderClozeSentence = (sentence, targetWord, isDrill) => {
    if (!sentence) return <span className="text-stone-500 italic font-body">No example available.</span>;
    const displaySentence = script === 'TC' ? contextConvert(sentence) : sentence;
    if (!isDrill || !targetWord) return <span className="font-cn">{displaySentence}</span>;
    
    const displayTargetWord = script === 'TC' ? contextConvert(targetWord) : targetWord;
    const targets = displayTargetWord.split(/[(\uff08]/).map(str => str.replace(/[)\uff09]/g, '').trim()).filter(str => str.length > 0).sort((a, b) => b.length - a.length);
    if (targets.length === 0) return <span className="font-cn">{displaySentence}</span>;
    
    const regex = new RegExp(`(${targets.map(escapeRegExp).join('|')})`, 'gi');
    const parts = displaySentence.split(regex);
    if (parts.length === 1) return <span className="font-cn">{displaySentence}</span>;

    return (
        <span className="break-words break-all font-cn">
            {parts.map((part, i) => {
                const isMatch = targets.some(tgt => tgt.toLowerCase() === part.trim().toLowerCase());
                if (isMatch) return ( <span key={i} className="inline-block border-b-2 border-rose-600 text-transparent bg-rose-950/40 mx-1 min-w-[60px] animate-pulse select-none text-center tracking-widest rounded px-2 font-bold cursor-default align-bottom font-cn">[ ... ]</span> );
                return <React.Fragment key={i}>{part}</React.Fragment>;
            })}
        </span>
    );
  };

  const getStruggleSourceCards = useCallback(() => {
      const today = todayKey();
      let sourceCards = [...filteredCards];
      if (drillConfig.scope === 'due') sourceCards = sourceCards.filter(card => !card.dueDate || card.dueDate <= today);
      if (drillConfig.scope === 'weak') sourceCards = sourceCards.filter(card => (card.streak || 0) < 0);
      if (drillConfig.scope === 'difficult') sourceCards = sourceCards.filter(card => difficultyScore(card) >= 4 || (card.ease || 2.5) < 2.2);
      if (drillConfig.scope === 'new') sourceCards = sourceCards.filter(card => totalReviewsForCard(card) === 0);
      if (drillConfig.scope === 'tag' && drillConfig.tag !== 'All') sourceCards = sourceCards.filter(card => (card.tags || []).includes(drillConfig.tag));
      return sourceCards
          .sort((a, b) => {
              if (drillConfig.scope === 'new') return String(b.dueDate || '').localeCompare(String(a.dueDate || ''));
              return difficultyScore(b) - difficultyScore(a);
          })
          .slice(0, Number(drillConfig.limit) || 25);
  }, [filteredCards, drillConfig]);

  const calculateQueueSize = useCallback(() => {
      let sourceCards = getStruggleSourceCards();
      return [
          drillConfig.flash ? sourceCards.length * 2 : 0,
          drillConfig.mcq ? sourceCards.length : 0,
          drillConfig.cloze ? sourceCards.filter(c => c.example && c.example.trim().length > 0 && c.hanzi).length : 0,
          drillConfig.nuance ? sourceCards.filter(c => c.example && c.distractors).length : 0,
          drillConfig.register ? sourceCards.length : 0,
          drillConfig.mono ? sourceCards.filter(c => c.definition_cn && c.definition_cn.trim().length > 1).length : 0
      ].reduce((sum, count) => sum + count, 0);
  }, [getStruggleSourceCards, drillConfig]);

  const recurringPromptCount = useMemo(() => [
      drillConfig.flash ? reviewCards.length * 2 : 0,
      drillConfig.mcq ? reviewCards.length : 0,
      drillConfig.cloze ? reviewCards.filter(c => c.example && c.example.trim().length > 0 && c.hanzi).length : 0,
      drillConfig.nuance ? reviewCards.filter(c => c.example && c.distractors).length : 0,
      drillConfig.register ? reviewCards.length : 0,
      drillConfig.mono ? reviewCards.filter(c => c.definition_cn && c.definition_cn.trim().length > 1).length : 0
  ].reduce((sum, count) => sum + count, 0), [reviewCards, drillConfig]);

  useEffect(() => {
    if (!autoPlayAudio || !activePainCard || currentAppView !== 'pain') return;
    setNuanceFeedback(null); 
    
    if(isMcq) {
        if(activePainCard._type === 'mcq-cloze' || activePainCard._type === 'mcq-nuance') handleSpeak(activePainCard.example);
        else if(activePainCard._mode === 'zh-en') handleSpeak(activePainCard.hanzi);
        return; 
    }
    if (isReverse && isFlipped) handleSpeak(activePainCard.hanzi);
    if (!isReverse && !isFlipped) {
        const timer = setTimeout(() => handleSpeak(activePainCard.hanzi), 300);
        return () => clearTimeout(timer);
    }
  }, [activePainCard, isFlipped, isReverse, isMcq, autoPlayAudio, handleSpeak, currentAppView]);

  const updateCardStats = useCallback(async (cardId, isRev, resultPayload) => {
    if (!cardId) return;
    
    const cardToUpdate = cards.find(c => c.id === cardId);
    let currentStreak = cardToUpdate?.streak || 0;
    let newStreak = currentStreak;

    let outcome = typeof resultPayload === 'object' ? resultPayload.status : resultPayload;
    let isClozeContext = typeof resultPayload === 'object' ? resultPayload.isCloze : false;
    let drillType = typeof resultPayload === 'object' ? resultPayload.type : null;

    let viewField = isClozeContext ? 'views_cloze' : (isRev ? 'views_reverse' : 'views_forward');
    let correctField = isClozeContext ? 'correct_cloze' : (isRev ? 'correct_reverse' : 'correct_forward');
    let incorrectField = isClozeContext ? 'incorrect_cloze' : (isRev ? 'incorrect_reverse' : 'incorrect_forward');

    const updates = { [viewField]: increment(1) };
    let nextEase = Number(cardToUpdate?.ease || 2.5);
    let nextInterval = Number(cardToUpdate?.interval || 0);
    
    let acts = { reviews: 1 };

    if (outcome === 'correct') {
        updates[correctField] = increment(1);
        newStreak = Math.min(50, currentStreak + 1);
        nextInterval = nextInterval <= 0 ? 1 : (nextInterval < 3 ? 3 : Math.max(4, Math.round(nextInterval * nextEase)));
        nextEase = Math.min(3.2, nextEase + 0.05);
        acts.correct = 1;
    } else if (outcome === 'incorrect') {
        updates[incorrectField] = increment(1);
        newStreak = Math.max(-50, currentStreak - 1);
        nextInterval = 0;
        nextEase = Math.max(1.3, nextEase - 0.25);
        acts.incorrect = 1;
    } else if (outcome === 'mastered') {
        updates[correctField] = increment(1);
        newStreak = 50;
        nextInterval = Math.max(180, nextInterval * 2 || 180);
        nextEase = Math.min(3.5, nextEase + 0.15);
        acts.correct = 1;
        acts.mastered = 1;
    } else {
        nextInterval = Math.max(0, nextInterval);
    }

    if (newStreak >= 50 && currentStreak < 50 && outcome !== 'mastered') acts.mastered = 1;
    if (newStreak <= -50 && currentStreak > -50) acts.necrosis = 1;

    trackActivity(acts);

    updates.streak = newStreak;
    const masteryField = isClozeContext ? 'mastery_cloze' : (drillType === 'mcq-nuance' ? 'mastery_nuance' : (drillType === 'mcq-def' ? 'mastery_mono' : (isRev ? 'mastery_production' : 'mastery_recognition')));
    const masteryDelta = outcome === 'correct' || outcome === 'mastered' ? 10 : (outcome === 'incorrect' ? -8 : 0);
    updates[masteryField] = Math.max(0, Math.min(100, (cardToUpdate?.[masteryField] || 0) + masteryDelta));
    updates.ease = nextEase;
    updates.interval = nextInterval;
    updates.lastReviewed = todayKey();
    updates.dueDate = outcome === 'view' ? (cardToUpdate?.dueDate || todayKey()) : addDaysKey(nextInterval);
    if (Math.abs(newStreak) >= 50) {
        updates.isMastered = true;
    } else {
        updates.isMastered = false; 
    }

    if (!user) {
        setCards(prev => prev.map(card => {
            if (card.id !== cardId) return card;
            const next = { ...card };
            Object.entries(updates).forEach(([key, value]) => {
                next[key] = REVIEW_COUNTER_FIELDS.has(key)
                    ? (next[key] || 0) + value
                    : value;
            });
            return next;
        }));
        return;
    }

    const docRef = doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary', cardId);
    try { await updateDoc(docRef, updates); } catch (err) { console.error("Update stats fail:", err); }
  }, [user, cards, trackActivity]);

  const handlePainNext = useCallback((result = 'view') => {
    if (activeReviewQueue.length === 0) return;
    const card = activeReviewQueue[currentCardIndex];
    if (!card) return;
    const isRev = card._mode === 'en-zh';
    const isClozeType = card._type === 'mcq-cloze';
    const payload = isClozeType || card._type === 'mcq-nuance' || card._type === 'mcq-def'
        ? { status: result, isCloze: isClozeType, type: card._type }
        : result;
    if (isReviewSession) {
        setSessionReport(prev => prev ? {
            ...prev,
            correct: prev.correct + (result === 'correct' ? 1 : 0),
            incorrect: prev.incorrect + (result === 'incorrect' ? 1 : 0),
            skipped: prev.skipped + (result === 'view' ? 1 : 0),
            mastered: prev.mastered + (result === 'mastered' ? 1 : 0),
            missed: result === 'incorrect' ? [{ hanzi: card.hanzi, meaning: card.meaning }, ...prev.missed.filter(item => item.hanzi !== card.hanzi)].slice(0, 8) : prev.missed
        } : prev);
    }
    if ((card.streak || 0) >= 49 && result !== 'mastered' && result === 'correct') updateCardStats(card.id, isRev, 'mastered');
    else updateCardStats(card.id, isRev, payload); 
    setIsFlipped(false);
    setNuanceFeedback(null);
    setMcqFeedback(null);
    if (isReviewSession && result !== 'view' && currentCardIndex + 1 >= activeReviewQueue.length) {
        setSessionCompleted(true);
        return;
    }
    setCurrentCardIndex(prev => (prev + 1) >= activeReviewQueue.length ? 0 : prev + 1);
  }, [currentCardIndex, activeReviewQueue, updateCardStats, isReviewSession]);

  const handlePainPrev = useCallback(() => {
    setIsFlipped(false);
    setNuanceFeedback(null);
    setMcqFeedback(null);
    setCurrentCardIndex(prev => (prev - 1) < 0 ? activeReviewQueue.length - 1 : prev - 1);
  }, [activeReviewQueue.length]);

  const generateDistractors = (target, deck, count = 3) => {
      let others = deck.filter(c => c.id !== target.id);
      if (others.length === 0) return []; 
      const shuffled = [...others];
      for (let i = shuffled.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [shuffled[i], shuffled[j]] = [shuffled[j], shuffled[i]]; }
      return shuffled.slice(0, count);
  };

  const hasHan = (value) => /[\u3400-\u9fff]/.test(String(value || ''));
  const cleanText = (value) => String(value || '').trim();
  const uniqueOptions = (items, getKey) => {
      const seen = new Set();
      return items.filter(item => {
          const key = cleanText(getKey(item));
          if (!key || seen.has(key)) return false;
          seen.add(key);
          return true;
      });
  };
  const shuffleOptions = (items) => {
      const shuffled = [...items];
      for (let i = shuffled.length - 1; i > 0; i--) {
          const j = Math.floor(Math.random() * (i + 1));
          [shuffled[i], shuffled[j]] = [shuffled[j], shuffled[i]];
      }
      return shuffled;
  };
  const makeCardOptions = (card, pool, getKey, count = 4) => {
      const correctKey = cleanText(getKey(card));
      if (!correctKey) return [];
      const candidates = uniqueOptions(pool.filter(item => item.id !== card.id && cleanText(getKey(item)) !== correctKey), getKey);
      const options = [card, ...shuffleOptions(candidates).slice(0, count - 1)];
      return options.length === count ? shuffleOptions(options) : [];
  };
  const makeNuanceOptions = (card, pool) => {
      const rawDistractors = cleanText(card.distractors)
          .split(/[,，;；|]/)
          .map(value => cleanText(value))
          .filter(value => hasHan(value) && value !== cleanText(card.hanzi))
          .map((hanzi, i) => ({ hanzi, isDistractor: true, id: `distractor-${i}-${Math.random()}` }));
      const fallback = pool
          .filter(item => item.id !== card.id && hasHan(item.hanzi))
          .map(item => ({ hanzi: item.hanzi, isDistractor: true, id: `fallback-${item.id}` }));
      const distractors = uniqueOptions([...rawDistractors, ...shuffleOptions(fallback)], item => item.hanzi).slice(0, 3);
      const options = [card, ...distractors];
      return options.length === 4 ? shuffleOptions(options) : [];
  };

  const buildPromptQueue = useCallback((sourceCards, config = drillConfig) => {
    const usableCards = sourceCards.filter(isReviewableCard);
    const chineseCards = usableCards.filter(card => hasHan(card.hanzi));
    const flashcards = config.flash ? usableCards.flatMap(card => [
        { ...card, _mode: 'zh-en', _type: 'flashcard', _uid: Math.random() },
        { ...card, _mode: 'en-zh', _type: 'flashcard', _uid: Math.random() }
    ]) : [];
    const mcqs = config.mcq ? usableCards.map(card => {
        const options = makeCardOptions(card, usableCards, item => item.meaning, 4);
        return options.length === 4 ? { ...card, _mode: 'zh-en', _type: 'mcq', _uid: Math.random(), _options: options } : null;
    }).filter(Boolean) : [];
    const clozeMcqs = config.cloze ? usableCards.filter(card => hasHan(card.example) && hasHan(card.hanzi)).map(card => {
        const options = makeCardOptions(card, chineseCards, item => item.hanzi, 4);
        return options.length === 4 ? { ...card, _mode: 'cloze-hanzi', _type: 'mcq-cloze', _uid: Math.random(), _options: options } : null;
    }).filter(Boolean) : [];
    const nuanceMcqs = config.nuance ? usableCards.filter(card => hasHan(card.example) && hasHan(card.hanzi)).map(card => {
        const options = makeNuanceOptions(card, chineseCards);
        return options.length === 4 ? { ...card, _mode: 'nuance', _type: 'mcq-nuance', _uid: Math.random(), _options: options } : null;
    }).filter(Boolean) : [];
    const registerMcqs = config.register
        ? usableCards
            .map(card => ({ ...card, register: getCardRegister(card), _mode: 'register', _type: 'mcq-register', _uid: Math.random(), _options: registerOptionList() }))
        : [];
    const monoMcqs = config.mono ? usableCards.filter(card => hasHan(card.definition_cn) && cleanText(card.definition_cn).length > 1).map(card => {
        const options = makeCardOptions(card, usableCards.filter(item => hasHan(item.definition_cn) && cleanText(item.definition_cn).length > 1), item => item.definition_cn, 4);
        return options.length === 4 ? { ...card, _mode: 'mono', _type: 'mcq-def', _uid: Math.random(), _options: options } : null;
    }).filter(Boolean) : [];
    const queue = shuffleOptions([...flashcards, ...mcqs, ...clozeMcqs, ...nuanceMcqs, ...registerMcqs, ...monoMcqs]);
    return { queue, stats: { flash: flashcards.length, mcq: mcqs.length, cloze: clozeMcqs.length, nuance: nuanceMcqs.length, register: registerMcqs.length, mono: monoMcqs.length } };
  }, [drillConfig]);

  const startDrillMode = () => {
    if (filteredCards.length === 0) return;
    const flashcards = filteredCards.flatMap(card => [ { ...card, _mode: 'zh-en', _type: 'flashcard', _uid: Math.random() }, { ...card, _mode: 'en-zh', _type: 'flashcard', _uid: Math.random() } ]);
    const mcqs = filteredCards.map(card => ({ ...card, _mode: 'zh-en', _type: 'mcq', _uid: Math.random(), _options: [...generateDistractors(card, filteredCards, 3), card].sort(() => Math.random() - 0.5) }));
    const clozeMcqs = filteredCards.filter(c => c.example && c.example.trim().length > 0 && c.hanzi).map(card => ({ ...card, _mode: 'cloze-hanzi', _type: 'mcq-cloze', _uid: Math.random(), _options: [...generateDistractors(card, filteredCards, 3), card].sort(() => Math.random() - 0.5) }));
    const nuanceMcqs = filteredCards.filter(c => c.example && c.distractors).map(card => ({ ...card, _mode: 'nuance', _type: 'mcq-nuance', _uid: Math.random(), _options: [card, ...card.distractors.split(/[,，]/).map(d => d.trim()).filter(Boolean).map((d, i) => ({ hanzi: d, isDistractor: true, id: `distractor-${i}-${Math.random()}` }))].sort(() => Math.random() - 0.5) }));
    const registerMcqs = filteredCards
        .filter(c => normalizeRegister(c.register))
        .map(card => ({ ...card, register: normalizeRegister(card.register), _mode: 'register', _type: 'mcq-register', _uid: Math.random(), _options: registerOptionList() }));
    const monoMcqs = filteredCards.filter(c => c.definition_cn).map(card => ({ ...card, _mode: 'mono', _type: 'mcq-def', _uid: Math.random(), _options: [...generateDistractors(card, filteredCards, 3), card].sort(() => Math.random() - 0.5) }));

    const queue = [...flashcards, ...mcqs, ...clozeMcqs, ...nuanceMcqs, ...registerMcqs, ...monoMcqs];
    for (let i = queue.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [queue[i], queue[j]] = [queue[j], queue[i]]; }

    setDrillQueue(queue); setInitialQueueSize(queue.length);
    setQueueStats({ flash: flashcards.length, mcq: mcqs.length, cloze: clozeMcqs.length, nuance: nuanceMcqs.length, register: registerMcqs.length, mono: monoMcqs.length });
    setIsDrillMode(true); setSessionCompleted(false); setIsFlipped(false); setNuanceFeedback(null); setMcqFeedback(null);
  };

  const startRecurringPain = () => {
    if (reviewCards.length === 0 || isStartingReview) return;
    setIsStartingReview(true);
    setPainMode('recurring');
    setSyncStatus('Building recurring review...');
    setTimeout(() => {
        const { queue, stats } = buildPromptQueue(reviewCards, drillConfig);
        if (queue.length === 0) {
            setIsStartingReview(false);
            setSyncStatus('');
            alert("Enable at least one recurring prompt type with available cards.");
            return;
        }
        setRecurringQueue(queue);
        setQueueStats(stats);
        setInitialQueueSize(queue.length);
        setSessionReport({ total: queue.length, correct: 0, incorrect: 0, skipped: 0, mastered: 0, missed: [] });
        setIsReviewSession(true);
        setIsDrillMode(false);
        setCurrentCardIndex(0);
        setSessionCompleted(false);
        setIsFlipped(false);
        setNuanceFeedback(null);
        setMcqFeedback(null);
        setIsStartingReview(false);
        setSyncStatus('');
    }, 0);
  };

  const exitPainSession = () => {
    setIsDrillMode(false);
    setIsReviewSession(false);
    setSessionCompleted(false);
    setDrillQueue([]);
    setRecurringQueue([]);
    setIsStartingReview(false);
    setIsFlipped(false);
    setNuanceFeedback(null);
    setMcqFeedback(null);
    setSessionReport(null);
  };

  const exitDrillMode = exitPainSession;

  const startConfiguredDrillMode = () => {
    if (filteredCards.length === 0) return;
    let sourceCards = getStruggleSourceCards();
    if (sourceCards.length === 0) return alert("No cards match the selected drill setup.");
    const built = buildPromptQueue(sourceCards, drillConfig);
    if (built.queue.length === 0) return alert("Enable at least one drill type with available cards.");
    setDrillQueue(built.queue);
    setInitialQueueSize(built.queue.length);
    setQueueStats(built.stats);
    setSessionReport({ total: built.queue.length, correct: 0, incorrect: 0, skipped: 0, mastered: 0, missed: [] });
    setIsDrillMode(true);
    setIsReviewSession(false);
    setSessionCompleted(false);
    setIsFlipped(false);
    setNuanceFeedback(null);
    setMcqFeedback(null);
    return;

    const flashcards = drillConfig.flash ? sourceCards.flatMap(card => [
        { ...card, _mode: 'zh-en', _type: 'flashcard', _uid: Math.random() },
        { ...card, _mode: 'en-zh', _type: 'flashcard', _uid: Math.random() }
    ]) : [];
    const mcqs = drillConfig.mcq ? sourceCards.map(card => ({ ...card, _mode: 'zh-en', _type: 'mcq', _uid: Math.random(), _options: [...generateDistractors(card, sourceCards, 3), card].sort(() => Math.random() - 0.5) })) : [];
    const clozeMcqs = drillConfig.cloze ? sourceCards.filter(c => c.example && c.example.trim().length > 0 && c.hanzi).map(card => ({ ...card, _mode: 'cloze-hanzi', _type: 'mcq-cloze', _uid: Math.random(), _options: [...generateDistractors(card, sourceCards, 3), card].sort(() => Math.random() - 0.5) })) : [];
    const nuanceMcqs = drillConfig.nuance ? sourceCards.filter(c => c.example && c.distractors).map(card => ({ ...card, _mode: 'nuance', _type: 'mcq-nuance', _uid: Math.random(), _options: [card, ...card.distractors.split(/[,，]/).map(d => d.trim()).filter(Boolean).map((d, i) => ({ hanzi: d, isDistractor: true, id: `distractor-${i}-${Math.random()}` }))].sort(() => Math.random() - 0.5) })) : [];
    const registerMcqs = drillConfig.register
        ? sourceCards
            .filter(c => normalizeRegister(c.register))
            .map(card => ({ ...card, register: normalizeRegister(card.register), _mode: 'register', _type: 'mcq-register', _uid: Math.random(), _options: registerOptionList() }))
        : [];
    const monoMcqs = drillConfig.mono ? sourceCards.filter(c => c.definition_cn).map(card => ({ ...card, _mode: 'mono', _type: 'mcq-def', _uid: Math.random(), _options: [...generateDistractors(card, sourceCards, 3), card].sort(() => Math.random() - 0.5) })) : [];

    const queue = [...flashcards, ...mcqs, ...clozeMcqs, ...nuanceMcqs, ...registerMcqs, ...monoMcqs];
    if (queue.length === 0) return alert("Enable at least one drill type with available cards.");
    for (let i = queue.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [queue[i], queue[j]] = [queue[j], queue[i]]; }

    setDrillQueue(queue);
    setInitialQueueSize(queue.length);
    setQueueStats({ flash: flashcards.length, mcq: mcqs.length, cloze: clozeMcqs.length, nuance: nuanceMcqs.length, register: registerMcqs.length, mono: monoMcqs.length });
    setSessionReport({ total: queue.length, correct: 0, incorrect: 0, skipped: 0, mastered: 0, missed: [] });
    setIsDrillMode(true);
    setIsReviewSession(false);
    setSessionCompleted(false);
    setIsFlipped(false);
    setNuanceFeedback(null);
    setMcqFeedback(null);
  };

  const handleDrillAction = useCallback((action, e) => {
    if(e) e.stopPropagation();
    setDrillQueue(prevQueue => {
        if (prevQueue.length === 0) return prevQueue;
        const current = prevQueue[0];
        setSessionReport(prev => prev ? {
            ...prev,
            correct: prev.correct + (action === 'right' ? 1 : 0),
            incorrect: prev.incorrect + (action === 'again' ? 1 : 0),
            skipped: prev.skipped + (action === 'skip' ? 1 : 0),
            mastered: prev.mastered + (action === 'mastered' ? 1 : 0),
            missed: action === 'again' ? [{ hanzi: current.hanzi, meaning: current.meaning }, ...prev.missed.filter(item => item.hanzi !== current.hanzi)].slice(0, 8) : prev.missed
        } : prev);
        const isRev = current._mode === 'en-zh'; const isClozeType = current._type === 'mcq-cloze';
        const freshCard = cards.find(c => c.id === current.id) || current;
        let currentStreak = freshCard.streak || 0;
        const isMercyRule = currentStreak >= 49; 

        let result = action === 'right' ? 'correct' : (action === 'again' ? 'incorrect' : 'view');
        if (action === 'mastered' || (isMercyRule && action === 'right')) result = 'mastered';

        // Fire and forget (Asynchronous execution to unblock UI)
        updateCardStats(current.id, isRev, isClozeType || current._type === 'mcq-nuance' || current._type === 'mcq-def' ? { status: result, isCloze: isClozeType, type: current._type } : result);
        
        const rest = prevQueue.slice(1);
        if (action === 'again') {
            const newQueue = [...rest]; newQueue.splice(Math.min(rest.length, Math.floor(Math.random() * 3) + 2), 0, current); return newQueue;
        } else if ((action === 'skip' || action === 'right') && !isMercyRule && result !== 'mastered') { return [...rest, current]; } 
        else { if (rest.length === 0) setSessionCompleted(true); return rest; }
    });
    setIsFlipped(false); setNuanceFeedback(null); setMcqFeedback(null);
  }, [updateCardStats, cards]);

  const handleMcqSelect = useCallback((selectedOption) => {
     if (!activePainCard || !isMcq || mcqFeedback) return;
     const targetRegister = getCardRegister(activePainCard);
     const correctOption = activePainCard._type === 'mcq-register'
        ? activePainCard._options?.find(option => normalizeRegister(option.value || option.label) === targetRegister)
        : activePainCard._options?.find(option => !option.isDistractor && option.id === activePainCard.id);
     let isCorrect = activePainCard._type === 'mcq-register' ? normalizeRegister(selectedOption.value || selectedOption.label) === targetRegister : (activePainCard._type === 'mcq-nuance' ? (!selectedOption.isDistractor && selectedOption.id === activePainCard.id) : selectedOption.id === activePainCard.id);
     const correctLabel = activePainCard._type === 'mcq-register'
        ? (correctOption?.label || targetRegister || 'Correct option')
        : (isMonoDef ? (correctOption?.definition_cn || activePainCard.definition_cn) : (isCloze || isNuance ? (correctOption?.hanzi || activePainCard.hanzi) : (correctOption?.meaning || activePainCard.meaning)));
     const selectedId = selectedOption.id || selectedOption.value || selectedOption.label;
     const correctId = correctOption?.id || correctOption?.value || correctOption?.label || activePainCard.id;
     setMcqFeedback({
         selectedId,
         isCorrect,
         correctId,
         correctLabel,
         action: isCorrect ? 'right' : 'again'
     });

     let feedbackText = activePainCard._type === 'mcq-nuance' ? (activePainCard.nuance_tip || "Nuance mismatch.") : null;
     if (feedbackText) setNuanceFeedback({ text: feedbackText, type: isCorrect ? 'correct' : 'incorrect' });
  }, [activePainCard, isMcq, mcqFeedback, isCloze, isNuance, isMonoDef]);

  const handlePainDelete = async (e) => {
    e.stopPropagation();
    if (!activePainCard) return;
    if (window.confirm("Delete this card? There is no undo.")) {
      if (!user) {
        setCards(prev => prev.filter(card => card.id !== activePainCard.id));
        return;
      }
      try { await deleteDoc(doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary', activePainCard.id)); } 
      catch (err) { console.error("Error deleting:", err); }
    }
  };

  const updateKnownStatus = useCallback(async (ids, makeKnown = true) => {
      const idList = Array.isArray(ids) ? ids.filter(Boolean) : [ids].filter(Boolean);
      if (idList.length === 0) return;
      const updates = makeKnown ? knownCardFields() : reactivateCardFields();
      if (!user) {
          setCards(prev => prev.map(card => idList.includes(card.id) ? { ...card, ...updates } : card));
          setSelectedCardIds(prev => {
              const next = new Set(prev);
              idList.forEach(id => next.delete(id));
              return next;
          });
          return;
      }
      try {
          const batch = writeBatch(db);
          idList.forEach(id => batch.update(doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary', id), updates));
          await batch.commit();
          setSelectedCardIds(prev => {
              const next = new Set(prev);
              idList.forEach(id => next.delete(id));
              return next;
          });
      } catch (err) {
          console.error("Known status update failed:", err);
          alert("Could not update known status.");
      }
  }, [user]);

  const markActiveCardKnown = useCallback((e) => {
      if (e) e.stopPropagation();
      if (!activePainCard) return;
      if (isDrillMode) handleDrillAction('mastered', e);
      else if (isReviewSession) handlePainNext('mastered');
      else updateKnownStatus(activePainCard.id, true);
  }, [activePainCard, isDrillMode, isReviewSession, handleDrillAction, handlePainNext, updateKnownStatus]);

  const skipActiveCard = useCallback((e) => {
      if (e) e.stopPropagation();
      if (!activePainCard) return;
      if (isDrillMode) handleDrillAction('skip', e);
      else handlePainNext('view');
  }, [activePainCard, isDrillMode, handleDrillAction, handlePainNext]);

  const continueAfterMcq = useCallback((e) => {
      if (e) e.stopPropagation();
      if (!activePainCard || !mcqFeedback) return;
      if (isDrillMode) handleDrillAction(mcqFeedback.action, e);
      else handlePainNext(mcqFeedback.isCorrect ? 'correct' : 'incorrect');
  }, [activePainCard, mcqFeedback, isDrillMode, handleDrillAction, handlePainNext]);

  const handleSaveCloudConfig = () => {
      try {
          const parsed = JSON.parse(cloudConfigDraft || '{}');
          if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) throw new Error("Config must be a JSON object.");
          localStorage.setItem(CLOUD_CONFIG_STORE_KEY, JSON.stringify(parsed));
          setSyncStatus("Cloud config saved. Reloading to apply it...");
          setTimeout(() => window.location.reload(), 600);
      } catch (err) {
          setSyncStatus("Cloud config is not valid JSON.");
      }
  };

  const handleClearCloudConfig = () => {
      localStorage.removeItem(CLOUD_CONFIG_STORE_KEY);
      setCloudConfigDraft('{}');
      setSyncStatus("Cloud config removed. Reloading into local mode...");
      setTimeout(() => window.location.reload(), 600);
  };

  const verifyCloudWritable = async (label = 'Cloud write test') => {
      if (!user) throw new Error("Cloud is not signed in. Enable Anonymous sign-in in Firebase Authentication, then reload.");
      const testRef = doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'diagnostics', 'write-test');
      try {
          await withCloudTimeout(setDoc(testRef, {
              ok: true,
              label,
              uid: user.uid,
              archive: cloudArchiveId,
              updatedAt: new Date().toISOString()
          }, { merge: true }), label, 15000);
      } catch (err) {
          const detail = err?.code ? `${err.code}: ${err.message || ''}` : (err?.message || 'unknown error');
          throw new Error(`${label} failed before data upload. Firebase path: artifacts/${appId}/users/${cloudArchiveId}. Signed-in uid: ${user.uid}. Details: ${detail}`);
      }
  };

  const writeArchiveToCloud = async (archive = {}) => {
      await verifyCloudWritable('Archive cloud write test');
      const sourceLibrary = archive.library?.length ? archive.library : library;
      const sourceCards = archive.cards?.length ? archive.cards : cards;
      const sourceUserDict = archive.userDict && Object.keys(archive.userDict).length ? archive.userDict : userDict;
      const sourceActivityData = archive.activityData?.length ? archive.activityData : activityData;
      const sourceAppState = {
          conversionCodex: archive.conversionCodex || conversionCodex,
          recentHarvests: archive.recentHarvests || recentHarvests,
          segmentationOverrides: archive.segmentationOverrides || segmentationOverrides,
          segmentAnnotations: archive.segmentAnnotations || segmentAnnotations,
          script,
          mode,
          updatedAt: new Date().toISOString()
      };

      const msRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'manuscripts');
      const vocabRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary');
      const dictRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'dictionary');
      const activityRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'activity');
      const appStateRef = doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'appState', 'current');
      const commitChunks = async (items, writeItem) => {
          for (let i = 0; i < items.length; i += CLOUD_BATCH_SIZE) {
              const batch = writeBatch(db);
              items.slice(i, i + CLOUD_BATCH_SIZE).forEach(item => writeItem(batch, item));
              await withCloudTimeout(batch.commit(), 'Archive upload');
              reportProgress('Uploading archive', Math.min(i + CLOUD_BATCH_SIZE, items.length), items.length);
          }
      };
      let manuscriptDocs = [];
      sourceLibrary.forEach(item => {
          const id = item.id || makeId('ms');
          const { meta, chunks } = splitManuscriptForCloud({ ...item, id });
          manuscriptDocs.push({ id, data: meta });
          chunks.forEach(chunk => manuscriptDocs.push({ id: chunk.id, data: chunk }));
      });
      await commitChunks(manuscriptDocs, (batch, item) => batch.set(doc(msRef, item.id), item.data));
      await commitChunks(sourceCards, (batch, item) => batch.set(doc(vocabRef, item.id || makeId('card')), item));
      await commitChunks(Object.entries(sourceUserDict), (batch, [term, data]) => batch.set(doc(dictRef, term.replace(/\//g, '_')), data));
      await commitChunks(sourceActivityData, (batch, item) => batch.set(doc(activityRef, item.date || makeId('activity')), item));
      await withCloudTimeout(setDoc(appStateRef, sourceAppState, { merge: true }), 'Archive state upload');
  };

  const pushLocalDataToCloud = async () => {
      if (!user) {
          setSyncStatus("Cloud is not active in this run. Paste Firebase config and reload with the Firebase-enabled build first.");
          return;
      }
      setIsProcessing(true);
      setSyncStatus("Pushing local state to cloud...");
      try {
          await writeArchiveToCloud(preservedLocalArchiveRef.current || {});
          setSyncStatus("Cloud push complete. Texts, cards, annotations, glossary, and review state will live-sync.");
      } catch (err) {
          console.error("Cloud push failed:", err);
          setSyncStatus("Cloud push failed. Check the Firebase config and Firestore rules.");
      } finally {
          setIsProcessing(false);
      }
  };

  const runCloudDiagnostic = async () => {
      setIsProcessing(true);
      setSyncStatus("Testing Firebase write access...");
      try {
          await verifyCloudWritable('Manual cloud diagnostic');
          setSyncStatus(`Cloud diagnostic passed. Archive: ${cloudArchiveId}. UID: ${user.uid}.`);
      } catch (err) {
          console.error("Cloud diagnostic failed:", err);
          setSyncStatus(err.message || "Cloud diagnostic failed.");
      } finally {
          setIsProcessing(false);
      }
  };

  const handleAddCard = async (e) => {
    e.preventDefault();
    try {
      const card = {...newCard, tags: String(newCard.tags || '').split(',').map(t => t.trim()).filter(Boolean), ...createStats()};
      if (user) await addDoc(collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary'), card);
      else setCards(prev => [{ ...card, id: makeId('card') }, ...prev]);
      setNewCard({ hanzi: '', pinyin: '', meaning: '', notes: '', category: 'Harvested Text', tags: '', example: '', example_meaning: '', distractors: '', nuance_tip: '', register: '', definition_cn: '' });
      setShowAddCardModal(false);
    } catch (err) { console.error("Error adding:", err); }
  };

  const saveEditedCard = async () => {
      if (!editingCard) return;
      const cleanCard = {
          ...editingCard,
          tags: Array.isArray(editingCard.tags) ? editingCard.tags : String(editingCard.tags || '').split(',').map(t => t.trim()).filter(Boolean)
      };
      if (!user) {
          setCards(prev => prev.map(card => card.id === cleanCard.id ? cleanCard : card));
          setEditingCard(null);
          return;
      }
      try {
          await updateDoc(doc(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary', cleanCard.id), cleanCard);
          setEditingCard(null);
      } catch (err) {
          console.error("Card edit failed:", err);
          alert("Card edit failed.");
      }
  };

  const mergeDuplicateGroup = (term) => {
      const group = cards.filter(card => card.hanzi === term);
      if (group.length < 2) return;
      const [primary, ...rest] = group;
      const merged = rest.reduce((acc, card) => ({
          ...acc,
          pinyin: acc.pinyin || card.pinyin,
          meaning: acc.meaning || card.meaning,
          notes: [acc.notes, card.notes].filter(Boolean).join(' | '),
          example: acc.example || card.example,
          example_meaning: acc.example_meaning || card.example_meaning,
          distractors: acc.distractors || card.distractors,
          nuance_tip: acc.nuance_tip || card.nuance_tip,
          register: acc.register || card.register,
          definition_cn: acc.definition_cn || card.definition_cn,
          tags: [...new Set([...(acc.tags || []), ...(card.tags || [])])],
          streak: Math.max(acc.streak || 0, card.streak || 0),
          ease: Math.max(acc.ease || 2.5, card.ease || 2.5),
          interval: Math.max(acc.interval || 0, card.interval || 0),
          dueDate: [acc.dueDate, card.dueDate].filter(Boolean).sort()[0] || todayKey()
      }), primary);
      setCards(prev => [merged, ...prev.filter(card => card.hanzi !== term)]);
  };

  const saveSegmentationDraft = () => {
      if (!selection?.segmentId) return;
      const parts = segmentationDraft.split(/\s+/).map(item => item.trim()).filter(Boolean);
      setSegmentationOverrides(prev => ({ ...prev, [selection.segmentId]: parts }));
  };

  const saveAnnotationDraft = () => {
      if (!selection?.segmentId) return;
      setSegmentAnnotations(prev => ({ ...prev, [selection.segmentId]: annotationDraft }));
  };

  const handleClearDatabase = async () => {
    if (!window.confirm("WARNING: Deletes ALL PAIN cards. Cannot undo.")) return;
    setIsProcessing(true);
    if (!user) {
        setCards([]);
        setIsProcessing(false);
        return;
    }
    try {
        const snapshot = await getDocs(collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary'));
        const batch = writeBatch(db);
        snapshot.docs.forEach(doc => batch.delete(doc.ref));
        await batch.commit(); setCards([]); 
    } catch (err) { console.error(err); } finally { setIsProcessing(false); }
  };

  const handlePainImportData = async () => {
    setPainImportError(''); setIsProcessing(true);
    try {
      const parsedData = painImportAnalysis?.valid || [];
      if (!Array.isArray(parsedData) || parsedData.length === 0) throw new Error("No valid data found.");
      reportProgress('Preparing PAIN import', 0, parsedData.length, 'pain-import');
      const localReadyData = parsedData.map(item => ({ ...createStats(), ...item, id: item.id || makeId('card') }));
      setCards(prev => [...localReadyData, ...prev]);

      if (!user) {
          reportProgress('PAIN cards stored locally', parsedData.length, parsedData.length, 'pain-import');
          clearProgressSoon(`Stored ${parsedData.length} PAIN cards locally.`);
          setPainImportInput(''); setShowPainImportModal(false);
          return;
      }
      await verifyCloudWritable('PAIN card cloud write test');
      
      const collRef = collection(db, 'artifacts', appId, 'users', cloudArchiveId, 'vocabulary');
      let batches = [];
      let currentBatch = writeBatch(db);
      let opCount = 0;
      let committed = 0;

      for (const item of localReadyData) {
          if (item.hanzi && item.meaning) {
              currentBatch.set(doc(collRef, item.id), item);
              opCount++;
              if (opCount === CLOUD_BATCH_SIZE) { batches.push({ batch: currentBatch, itemCount: opCount }); currentBatch = writeBatch(db); opCount = 0; }
          }
      }
      if (opCount > 0) batches.push({ batch: currentBatch, itemCount: opCount });
      for (const { batch, itemCount } of batches) {
          reportProgress('Uploading PAIN cards', committed, parsedData.length, 'pain-import');
          await withCloudTimeout(batch.commit(), 'PAIN card upload');
          committed = Math.min(parsedData.length, committed + itemCount);
          reportProgress('Uploading PAIN cards', committed, parsedData.length, 'pain-import');
      }
      clearProgressSoon(`Uploaded ${parsedData.length} PAIN cards.`);

      setPainImportInput(''); setShowPainImportModal(false);
    } catch (e) {
      console.error("PAIN import failed:", e);
      setPainImportError(`Cloud upload failed: ${e.message || 'unknown error'}. Parsed cards were kept on this device; check Firebase rules/config, then try Push Local Archive.`);
      setSyncStatus(`PAIN import failed: ${e.message || 'unknown error'}`);
    } finally { setIsProcessing(false); }
  };

  const handleExportBackup = () => {
      const payload = {
          exported_at: new Date().toISOString(),
          library,
          cards,
          userDict,
          activityData,
          conversionCodex,
          recentHarvests,
          segmentationOverrides,
          segmentAnnotations
      };
      const blob = new Blob([JSON.stringify(payload, null, 2)], { type: 'application/json;charset=utf-8' });
      const url = URL.createObjectURL(blob);
      const link = document.createElement('a');
      link.href = url;
      link.download = `occult-sinologist-backup-${new Date().toISOString().slice(0, 10)}.json`;
      document.body.appendChild(link);
      link.click();
      document.body.removeChild(link);
      URL.revokeObjectURL(url);
  };

  const handleBackupRestore = (event) => {
      const file = event.target.files?.[0];
      if (!file) return;
      const reader = new FileReader();
      reader.onload = async (e) => {
          try {
              const payload = JSON.parse(e.target.result);
              if (!payload || (!Array.isArray(payload.library) && !Array.isArray(payload.cards))) throw new Error("Invalid backup");
              if (!window.confirm("Restore this backup? Current local state will be replaced.")) return;
              setIsProcessing(true);
              setLibrary(payload.library?.length ? payload.library : [DEMO_MANUSCRIPT]);
              setCards(payload.cards || []);
              setUserDict(payload.userDict || {});
              setActivityData(payload.activityData || []);
              setConversionCodex(payload.conversionCodex || {});
              setRecentHarvests(payload.recentHarvests || []);
              setSegmentationOverrides(payload.segmentationOverrides || {});
              setSegmentAnnotations(payload.segmentAnnotations || {});
              setActiveManuscriptId(null);
              setCurrentCardIndex(0);
              if (user) {
                  setSyncStatus("Restoring backup to cloud...");
                  await writeArchiveToCloud(payload);
                  setSyncStatus("Backup restored to cloud. Other devices will live-sync.");
              }
          } catch (err) {
              alert("Backup restore failed. The file does not look like an app backup.");
          } finally {
              setIsProcessing(false);
              if (backupInputRef.current) backupInputRef.current.value = null;
          }
      };
      reader.readAsText(file);
  };

  // --- CONTINUOUS KEYBOARD TRIGGERS (Bypassing OS Debounce) ---
  const keyboardStateRef = useRef({});
  useEffect(() => {
      keyboardStateRef.current = {
          currentAppView, showAddCardModal, showPainImportModal, activePainCard, isDrillMode, 
          isReverse, isFlipped, isMcq, handleDrillAction, handlePainPrev, handlePainNext, 
          handleSpeak, nuanceFeedback, mcqFeedback, handleMcqSelect, skipActiveCard, continueAfterMcq,
          markActiveCardKnown, setIsFlipped, showStatsModal, showManualModal
      };
  });

  useEffect(() => {
      const intervals = {};
      
      const triggerContinuous = (code) => {
          const state = keyboardStateRef.current;
          if (state.currentAppView !== 'pain' || state.showAddCardModal || state.showPainImportModal || state.nuanceFeedback || state.mcqFeedback || state.showStatsModal || state.showManualModal) return;
          if (!state.activePainCard) return;
          
          if (code === 'KeyW') { if (state.isDrillMode) state.handleDrillAction('again'); else state.handlePainNext('incorrect'); }
          if (code === 'KeyR') { if (state.isDrillMode) state.handleDrillAction('right'); else state.handlePainNext('correct'); }
      };

      const handleKeyDown = (e) => {
          const state = keyboardStateRef.current;
          if (state.currentAppView !== 'pain') return;
          if (state.showAddCardModal || state.showPainImportModal || state.nuanceFeedback || state.showStatsModal || state.showManualModal) return;
          if (state.mcqFeedback) {
              if (['Enter', 'Space', 'ArrowRight', 'KeyD'].includes(e.code)) {
                  e.preventDefault();
                  state.continueAfterMcq(e);
              } else if (e.code === 'KeyE') {
                  e.preventDefault();
                  state.markActiveCardKnown(e);
              } else if (e.code === 'ArrowLeft' || e.code === 'KeyA') {
                  e.preventDefault();
                  state.skipActiveCard(e);
              }
              return;
          }
          if (!state.activePainCard && !state.isDrillMode) return;

          // Trap continuous triggers (W & R)
          if (e.code === 'KeyW' || e.code === 'KeyR') {
              if (e.repeat) return; // Ignore OS native repeat
              e.preventDefault(); // Stop unwanted browser interactions
              isRapidFiringRef.current = true;
              if (!intervals[e.code]) {
                  triggerContinuous(e.code); // Fire immediate
                  intervals[e.code] = setInterval(() => triggerContinuous(e.code), 180); // Fire unthrottled
              }
              return;
          }

          // Single Action Triggers
          if (state.isMcq && state.activePainCard?._options) {
               let idx = -1;
               if (e.code === 'KeyZ') idx = 0; else if (e.code === 'KeyX') idx = 1; else if (e.code === 'KeyC') idx = 2; else if (e.code === 'KeyV') idx = 3;
               if (idx >= 0 && state.activePainCard._options[idx]) { state.handleMcqSelect(state.activePainCard._options[idx]); return; }
          }

          switch(e.code) {
              case 'Space': case 'KeyF':
                  if (!state.isMcq) { e.preventDefault(); state.setIsFlipped(prev => !prev); }
                  break;
              case 'KeyS':
                  if (state.activePainCard) {
                       if (state.isMcq && state.activePainCard._mode === 'zh-en') state.handleSpeak(state.activePainCard.hanzi);
                       else if (state.activePainCard._type === 'mcq-cloze') state.handleSpeak(state.activePainCard.example);
                       else if (state.isDrillMode && state.isReverse && !state.isFlipped) { if (state.activePainCard.example) state.handleSpeak(state.activePainCard.example); }
                       else state.handleSpeak(state.activePainCard.hanzi);
                  }
                  break;
              case 'ArrowLeft': case 'KeyA': if (state.isDrillMode) state.handleDrillAction('again'); else state.handlePainPrev(); break;
              case 'ArrowRight': case 'KeyD': state.skipActiveCard(e); break;
              case 'KeyE': state.markActiveCardKnown(e); break; 
              default: break;
          }
      };

      const handleKeyUp = (e) => {
          if (intervals[e.code]) {
              clearInterval(intervals[e.code]);
              delete intervals[e.code];
          }
          if (Object.keys(intervals).length === 0) {
              isRapidFiringRef.current = false;
          }
      };

      const clearAllIntervals = () => {
          Object.values(intervals).forEach(clearInterval);
          for (let key in intervals) delete intervals[key];
          isRapidFiringRef.current = false;
      };

      window.addEventListener('keydown', handleKeyDown);
      window.addEventListener('keyup', handleKeyUp);
      window.addEventListener('blur', clearAllIntervals); // Safety catch
      
      return () => {
          window.removeEventListener('keydown', handleKeyDown);
          window.removeEventListener('keyup', handleKeyUp);
          window.removeEventListener('blur', clearAllIntervals);
          clearAllIntervals();
      };
  }, []); 

  const getCategoryColor = (cat) => {
    if (cat === 'Political Science') return 'bg-rose-900/40 text-rose-200 border-rose-800';
    if (cat === 'Literature' || cat === 'Lit') return 'bg-amber-900/40 text-amber-200 border-amber-800';
    return 'bg-neutral-800 text-neutral-300 border-neutral-700';
  };

  // --- RENDER HELPERS (READER) ---
  const renderInteractiveText = (scText, segmentId) => {
    let segments = segmentationOverrides[segmentId] || (typeof Intl !== 'undefined' && 'Segmenter' in Intl ? Array.from(new Intl.Segmenter('zh-CN', { granularity: 'word' }).segment(scText)).map(s => s.segment) : scText.split(''));
    if(segments.join('')!==scText)segments=Array.from(scText);
    let cursor=0;
    return (
        <span onMouseUp={() => handleTextMouseUp(segmentId)} className="inline-block font-cn">
            {segments.map((seg, idx) => {
                const start=cursor;cursor+=seg.length;
                const isKnown = !!userDict[seg] || !!MOCK_DICT[seg];
                const painCard = cards.find(c => c.hanzi === seg);
                
                let dynamicStyle = { className: 'text-stone-500 hover:text-stone-300 transition-colors', style: {} }; 
                
                if (painCard) {
                    dynamicStyle = getStreakStyle(painCard.streak || 0);
                } else if (isKnown) {
                    dynamicStyle = { className: 'text-stone-200 hover:text-rose-400 font-normal transition-colors', style: {} }; 
                }

                // Trinitarian Masking
                const displaySeg = script === 'TC' ? contextConvert(seg) : seg;

                return (
                    <span key={idx} role="button" tabIndex={0} aria-label={'Look up '+seg+' at '+start} data-source-start={start} data-source-end={cursor} data-segment-id={segmentId} onKeyDown={e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();e.stopPropagation();handleCharClick(seg,segmentId,start,true);}}} onClick={() => handleCharClick(seg, segmentId,start)} className={`cursor-pointer inline-block selection:bg-rose-900 selection:text-white font-cn ${dynamicStyle.className}`} style={{...dynamicStyle.style,...(selection?.segmentId===segmentId&&Number.isInteger(selection.start)&&start<selection.end&&cursor>selection.start?{background:'#78350f',color:'#fde68a',outline:'1px solid #d97706'}:{})}}>
                        {displaySeg}
                    </span>
                )
            })}
        </span>
    );
  };

  // --- DYNAMIC PAIN EFFECTS ---
  let activeEffect = { text: null, bgClass: '' };
  let cardStyle = { style: {}, className: '' };

  if (activePainCard) {
      const streak = activePainCard.streak || 0;
      activeEffect = getStreakWatermark(streak);
      cardStyle = getStreakStyle(streak);
  }

  return (
    <div className={`min-h-screen bg-[radial-gradient(ellipse_at_center,_var(--tw-gradient-stops))] from-rose-950 via-zinc-950 to-black font-body text-stone-300 flex flex-col overflow-x-hidden w-full max-w-full`}>
      
      <style>{`
        @import url('https://fonts.googleapis.com/css2?family=EB+Garamond:ital,wght@0,400;0,700;1,400;1,700&family=IM+Fell+English:ital@0;1&display=swap');
        
        body, .font-tech, .font-mono, input, textarea, select, button { font-family: 'EB Garamond', serif; }
        .font-heading, .font-gothic { font-family: 'IM Fell English', serif; }
        .font-body, .font-serif-main { font-family: 'EB Garamond', serif; }
        .font-cn { font-family: 'Kaiti TC', 'BiauKai', 'DFKai-SB', 'Kaiti', 'KaiTi', 'STKaiti', serif; }
        
        ::-webkit-scrollbar { width: 8px; }
        ::-webkit-scrollbar-track { background: #09090b; }
        ::-webkit-scrollbar-thumb { background: #292524; border: 1px solid #09090b; }
        ::-webkit-scrollbar-thumb:hover { background: #881337; }
        .custom-scrollbar::-webkit-scrollbar { width: 6px; }
        .custom-scrollbar::-webkit-scrollbar-thumb { background: #44403c; border-radius: 4px; }
        .custom-scrollbar::-webkit-scrollbar-thumb:hover { background: #e11d48; }
        
        .mandarin-contextual-sheet {position:fixed;right:0;top:0;bottom:0;width:min(440px,100%);max-height:100vh;}
        @media (max-width:639px){.mandarin-contextual-sheet{top:auto;width:100%;max-height:72dvh;}.classical-contextual-sheet{position:fixed;z-index:50;bottom:0;left:0;right:0;max-height:72dvh;overflow:auto;background:#1c1917;box-shadow:0 -8px 30px #000a;}}
        .coffin-btn { clip-path: polygon(10% 0, 90% 0, 100% 50%, 90% 100%, 10% 100%, 0 50%); }
        .perspective-1000 { perspective: 1000px; }
        .preserve-3d { transform-style: preserve-3d; }
        .backface-hidden { backface-visibility: hidden; }
        .rotate-y-180 { transform: rotateY(180deg); }
        @keyframes bloody-glow { 0%, 100% { text-shadow: 0 0 10px #ef4444, 0 0 20px #991b1b, 0 0 40px #7f1d1d; color: #fca5a5; } 50% { text-shadow: 0 0 20px #dc2626, 0 0 40px #991b1b, 0 0 60px #7f1d1d; color: #f87171; } }
        @keyframes divine-glow { 0%, 100% { text-shadow: 0 0 10px #10b981, 0 0 20px #065f46, 0 0 40px #064e3b; color: #6ee7b7; } 50% { text-shadow: 0 0 20px #34d399, 0 0 40px #065f46, 0 0 60px #064e3b; color: #a7f3d0; } }
        .shake { animation: shake 0.5s cubic-bezier(.36,.07,.19,.97) both; }
        @keyframes shake { 10%, 90% { transform: translate3d(-1px, 0, 0); } 20%, 80% { transform: translate3d(2px, 0, 0); } 30%, 50%, 70% { transform: translate3d(-4px, 0, 0); } 40%, 60% { transform: translate3d(4px, 0, 0); } }
      `}</style>

      {importProgress && !showPainImportModal && (
        <div className="fixed left-3 right-3 bottom-3 z-50 border border-rose-900/50 bg-black/95 backdrop-blur-md rounded-sm shadow-2xl p-3 md:left-auto md:w-96">
          <div className="flex items-center justify-between gap-3 mb-2">
            <div className="flex items-center gap-2 min-w-0">
              <Zap className="w-4 h-4 text-rose-500 animate-pulse shrink-0" />
              <span className="text-xs md:text-sm text-stone-200 uppercase tracking-widest truncate">{importProgress.label}</span>
            </div>
            <div className="flex items-center gap-2">
              <span className="text-[10px] md:text-xs text-stone-400 whitespace-nowrap">
                {importProgress.total ? `${importProgress.current} / ${importProgress.total}` : 'Working'}
              </span>
              <button onClick={() => setImportProgress(null)} className="text-stone-600 hover:text-stone-300 p-1" title="Hide progress"><X className="w-3 h-3" /></button>
            </div>
          </div>
          {importProgress.total > 0 && (
            <div className="h-2 bg-stone-900 border border-stone-800 rounded-sm overflow-hidden">
              <div
                className="h-full bg-rose-700 transition-all"
                style={{ width: `${Math.max(4, Math.min(100, Math.round((importProgress.current / importProgress.total) * 100)))}%` }}
              />
            </div>
          )}
          {syncStatus && <p className="text-[10px] md:text-xs text-stone-500 mt-2 break-words">{syncStatus}</p>}
        </div>
      )}

      <div className="flex-1 flex flex-col w-full max-w-full relative z-10">
          <div style={{padding:'8px 14px',textAlign:'center',background:'#32121e',color:'#f5d0d9',fontSize:14}}>Classical Desk v1.0 · Separate preview archive · No cloud sync · <a href="../" style={{color:'#fff',textDecoration:'underline'}}>Production app</a></div>
          <DefaultPackSetup/>
          <div style={{display:'flex',justifyContent:'flex-end',padding:'4px 12px'}}><ClassicalButton onClick={()=>setShowGrammarIndex(v=>!v)}>{showGrammarIndex?'Close Grammar Index':'Grammar Index'}</ClassicalButton></div>{showGrammarIndex&&<GrammarIndex packId={currentAppView.startsWith('classical')?'classical-chinese-reference':'modern-mandarin-reference'}/>}
          {/* --- UNIFIED HEADER --- */}
          <header className="border-b border-stone-800 bg-black/60 backdrop-blur-md p-4 flex flex-wrap gap-4 justify-between items-center shadow-2xl relative z-40 w-full max-w-full">
            <div className="flex items-center gap-4 md:gap-6">
              <div className="relative group cursor-pointer" onClick={() => setActiveManuscriptId(null)}>
                <Skull className="text-rose-800 w-8 h-8 group-hover:text-rose-600 group-hover:animate-pulse transition-colors duration-500" />
                <div className="absolute inset-0 bg-rose-600 blur-xl opacity-0 group-hover:opacity-20 transition-opacity duration-500"></div>
              </div>
              
              {/* HEMISPHERE SWITCHER */}
              <div className="flex bg-stone-900 rounded-sm p-1 border border-stone-800 overflow-x-auto max-w-full">
                 <button 
                    onClick={() => setCurrentAppView('reader')}
                    className={`px-3 md:px-4 py-1.5 text-[10px] md:text-xs font-body uppercase tracking-widest transition-colors rounded-sm flex items-center gap-2 whitespace-nowrap ${(currentAppView === 'reader' || currentAppView === 'classical-reader') ? 'bg-stone-800 text-rose-400 shadow-sm' : 'text-stone-500 hover:text-stone-300'}`}
                 >
                    <Scroll className="w-3 h-3"/> Athenaeum
                 </button>
                 <button 
                    onClick={() => setCurrentAppView('pain')}
                    className={`px-3 md:px-4 py-1.5 text-[10px] md:text-xs font-body uppercase tracking-widest transition-colors rounded-sm flex items-center gap-2 whitespace-nowrap ${(currentAppView === 'pain' || currentAppView === 'classical-review') ? 'bg-stone-800 text-rose-400 shadow-sm' : 'text-stone-500 hover:text-stone-300'}`}
                 >
                    <BrainCircuit className="w-3 h-3"/> PAIN Engine
                 </button>
              </div>
            </div>

            <div className="flex items-center gap-3 md:gap-4 flex-wrap justify-end">
              <div className="text-[10px] md:text-xs text-stone-500 font-body uppercase tracking-[0.2em] flex items-center gap-2 mr-0 md:mr-4 hidden sm:flex">
                 {currentAppView === 'classical-reader' ? 'Classical Desk' : currentAppView === 'classical-review' ? 'Classical review' : currentAppView === 'reader' ? 'Extraction' : 'Systematic Torture'}
                 <span className={`w-1.5 h-1.5 ${user ? 'bg-emerald-700' : 'bg-amber-700'} rounded-full inline-block shadow-[0_0_5px_rgba(4,120,87,0.8)]`} title={user ? "Cloud sync active" : "Local archive mode"}></span>
                 <span className="text-stone-600">{user ? 'Cloud' : 'Local'}</span>
              </div>

              <button onClick={() => setShowManualModal(true)} className="w-6 h-6 md:w-8 md:h-8 border border-stone-800 bg-zinc-950/80 rounded-sm flex items-center justify-center hover:border-rose-800 hover:text-rose-600 transition-all relative group overflow-hidden shrink-0" title="Codex of Operations"><Info className="w-4 h-4" /></button>
              <input type="file" ref={backupInputRef} onChange={handleBackupRestore} className="hidden" accept=".json" />
              <button onClick={handleExportBackup} className="w-6 h-6 md:w-8 md:h-8 border border-stone-800 bg-zinc-950/80 rounded-sm flex items-center justify-center hover:border-emerald-900 hover:text-emerald-400 transition-all shrink-0" title="Export full backup"><Save className="w-4 h-4" /></button>
              <button onClick={() => backupInputRef.current?.click()} className="w-6 h-6 md:w-8 md:h-8 border border-stone-800 bg-zinc-950/80 rounded-sm flex items-center justify-center hover:border-rose-800 hover:text-rose-500 transition-all shrink-0" title="Restore backup"><RotateCcw className="w-4 h-4" /></button>
              <button onClick={toggleScript} className="w-6 h-6 md:w-8 md:h-8 border border-stone-800 bg-zinc-950/80 rounded-sm flex items-center justify-center hover:border-rose-800 hover:text-rose-600 transition-all relative group overflow-hidden shrink-0"><span className="font-cn font-bold z-10 text-xs md:text-sm">{script === 'SC' ? '简' : '繁'}</span></button>

              {(currentAppView === 'reader' || currentAppView === 'classical-reader') && (
                  <button type="button" onClick={() => setCurrentAppView(currentAppView === 'reader' ? 'classical-reader' : 'reader')} style={classicalBtn} aria-pressed={currentAppView === 'classical-reader'}>{currentAppView === 'reader' ? 'Classical Desk' : 'Mandarin reader'}</button>
               )}
               {(currentAppView === 'pain' || currentAppView === 'classical-review') && (
                  <button type="button" onClick={() => setCurrentAppView(currentAppView === 'pain' ? 'classical-review' : 'pain')} style={classicalBtn} aria-pressed={currentAppView === 'classical-review'}>{currentAppView === 'pain' ? 'Classical review' : 'Mandarin PAIN'}</button>
               )}
               {currentAppView === 'reader' && activeManuscriptId && (
                <div className="flex items-center gap-2 flex-wrap justify-end">
                    <button onClick={harvestUnknownWords} className="flex items-center gap-1 md:gap-2 px-3 py-1 border border-stone-800 rounded-sm font-body text-[10px] uppercase tracking-widest transition-all bg-rose-950/20 text-rose-400 hover:bg-rose-900/40 hover:border-rose-800 shadow-[0_0_10px_rgba(225,29,72,0.1)]" title="Extract OOV Elements"><Ghost className="w-3 h-3 md:w-4 md:h-4" /> <span className="hidden sm:inline">Harvest OOV</span></button>
                    <button onClick={() => { setShowSentenceStudy(true); setSentenceIndex(0); setSentenceFlipped(false); }} className="flex items-center gap-1 md:gap-2 px-3 py-1 border border-stone-800 rounded-sm font-body text-[10px] uppercase tracking-widest transition-all bg-black/40 text-stone-400 hover:text-rose-400 hover:border-rose-800" title="Sentence Study"><BookOpen className="w-3 h-3 md:w-4 md:h-4" /> <span className="hidden sm:inline">Sentences</span></button>
                    <button onClick={() => setMode(prev => prev === 'bilingual' ? 'monolingual' : 'bilingual')} className="flex items-center gap-2 group cursor-pointer select-none">
                        <span className={`text-[10px] uppercase tracking-widest transition-colors font-body hidden sm:inline ${mode === 'monolingual' ? 'text-rose-600 font-bold shadow-rose-900' : 'text-stone-600'}`}>Mono</span>
                        <div className="relative w-8 md:w-10 h-4 md:h-5 bg-stone-900 border border-stone-800 rounded-full p-0.5 md:p-1 transition-colors group-hover:border-rose-900"><div className={`w-3 h-3 rounded-full bg-stone-300 shadow-md transform transition-transform duration-300 ${mode === 'bilingual' ? 'translate-x-4 md:translate-x-5 bg-rose-800' : 'translate-x-0'}`}></div></div>
                        <span className={`text-[10px] uppercase tracking-widest transition-colors font-body hidden sm:inline ${mode === 'bilingual' ? 'text-rose-600 font-bold' : 'text-stone-600'}`}>Dual</span>
                    </button>
                </div>
              )}

              {currentAppView === 'reader' && (
                 <>
                   <div className="h-6 w-px bg-stone-800 mx-1 md:mx-2 hidden sm:block"></div>
                   <input type="file" ref={fileInputRef} onChange={handleReaderFileUpload} className="hidden" accept=".json,.txt" />
                   <button onClick={() => setShowStatsModal(true)} className="flex items-center gap-1 md:gap-2 px-3 py-1 border border-stone-800 rounded-sm font-body text-[10px] uppercase tracking-widest transition-all bg-zinc-950/50 text-stone-400 hover:bg-stone-900 hover:text-stone-200" title="Analytics"><Activity className="w-3 h-3 md:w-4 md:h-4" /> <span className="hidden sm:inline">Analytics</span></button>
                   <button onClick={() => setShowLexiconModal(true)} className="text-stone-500 hover:text-rose-500 transition-colors flex items-center gap-1" title="Lexicon Manager"><Library className="w-4 h-4" /><span className="text-[10px] font-body uppercase hidden md:inline">Glossary</span></button>
                   <button onClick={() => setShowPasteModal(true)} className="text-stone-500 hover:text-rose-500 transition-colors" title="Scribe Manuscript"><Plus className="w-4 h-4" /></button>
                 </>
              )}

              {currentAppView === 'pain' && (
                 <>
                   <button onClick={() => setShowStatsModal(true)} className="flex items-center gap-1 md:gap-2 px-3 py-1 border border-stone-800 rounded-sm font-body text-[10px] uppercase tracking-widest transition-all bg-zinc-950/50 text-stone-400 hover:bg-stone-900 hover:text-stone-200" title="Analytics"><Activity className="w-3 h-3 md:w-4 md:h-4" /> <span className="hidden sm:inline">Analytics</span></button>
                   <button onClick={() => exportToTSV(cards, 'PAIN_Engine_Vocabulary.tsv')} className="text-stone-500 hover:text-emerald-400 transition-colors flex items-center gap-1" title="Export PAIN Vocabulary"><Download className="w-4 h-4" /><span className="text-[10px] font-body uppercase hidden md:inline">Export TSV</span></button>
                  <button onClick={openPainImportModal} className="text-stone-500 hover:text-rose-500 transition-colors flex items-center gap-1" title="Bulk Import"><FileSpreadsheet className="w-4 h-4" /><span className="text-[10px] font-body uppercase hidden md:inline">Import</span></button>
                   <button onClick={() => setShowDataAudit(true)} className="text-stone-500 hover:text-rose-500 transition-colors flex items-center gap-1" title="Data Quality Audit"><AlertCircle className="w-4 h-4" /><span className="text-[10px] font-body uppercase hidden md:inline">Audit</span></button>
                   <button onClick={() => setShowRelationGraph(true)} className="text-stone-500 hover:text-rose-500 transition-colors flex items-center gap-1" title="Relationship Graph"><Network className="w-4 h-4" /><span className="text-[10px] font-body uppercase hidden md:inline">Graph</span></button>
                   <span className="text-stone-500 text-xs">Preview · local only</span>
                   <button onClick={() => setShowAddCardModal(true)} className="text-stone-500 hover:text-rose-500 transition-colors flex items-center gap-1" title="Add Card" aria-label="Add Card"><Plus className="w-4 h-4" /><span className="text-[10px] font-body uppercase hidden md:inline">Add Card</span></button>
                 </>
              )}
            </div>
          </header>

          {/* ========================================================= */}
          {(currentAppView === 'classical-reader' || currentAppView === 'classical-review') && <ClassicalDesk key={currentAppView} view={currentAppView} navigate={setCurrentAppView} />}
          {/* ================= HEMISPHERE L: READER ==================== */}
          {/* ========================================================= */}
          {currentAppView === 'reader' && (
            <main className="flex-1 overflow-x-hidden overflow-y-auto p-4 md:p-8 relative w-full max-w-full">
              <div className="fixed top-1/2 left-1/2 -translate-x-1/2 -translate-y-1/2 w-[150vmin] h-[150vmin] max-w-[800px] max-h-[800px] pointer-events-none opacity-10 md:opacity-20 z-0">
                  <div className="w-full h-full border border-stone-800/30 rounded-full absolute animate-[spin_60s_linear_infinite]"></div>
                  <div className="w-[75%] h-[75%] border border-rose-900/10 rotate-45 absolute top-1/2 left-1/2 -translate-x-1/2 -translate-y-1/2"></div>
              </div>

              {!activeManuscriptId && (
                  <div className="relative z-10 max-w-7xl mx-auto animate-in fade-in zoom-in-95 duration-500 w-full">
                      {showOnboarding && (
                          <div className="mb-6 border border-rose-900/50 bg-black/50 p-4 md:p-6 rounded-sm shadow-2xl">
                              <div className="flex flex-col md:flex-row md:items-center justify-between gap-4">
                                  <div>
                                      <div className="text-[10px] uppercase tracking-widest text-rose-500 font-body mb-2">First-run path</div>
                                      <h3 className="font-heading text-2xl text-stone-100 italic mb-2">Build the loop: import, harvest, drill.</h3>
                                      <p className="text-sm text-stone-500 font-body italic">Start with a text, upload a glossary if you have one, harvest unknown terms, then send them into the PAIN Engine.</p>
                                  </div>
                                  <div className="flex flex-wrap gap-2 shrink-0">
                                      <button onClick={() => setShowPasteModal(true)} className="px-4 py-2 bg-rose-900/40 border border-rose-900 text-rose-200 text-[10px] uppercase tracking-widest rounded-sm">Import Text</button>
                                      <button onClick={() => setShowLexiconModal(true)} className="px-4 py-2 bg-stone-900 border border-stone-700 text-stone-300 text-[10px] uppercase tracking-widest rounded-sm">Glossary</button>
                                      <button onClick={() => { localStorage.setItem(`${LOCAL_STORE_KEY}-onboarded`, 'true'); setShowOnboarding(false); }} className="px-4 py-2 text-stone-500 text-[10px] uppercase tracking-widest rounded-sm">Dismiss</button>
                                  </div>
                              </div>
                          </div>
                      )}
                      <div className="text-center mb-10 md:mb-16 mt-4 md:mt-8 px-2">
                          <h2 className="font-heading text-4xl md:text-6xl text-stone-100 mb-2 md:mb-4 drop-shadow-xl font-bold italic">The Athenaeum</h2>
                          <p className="text-stone-500 font-body italic text-sm md:text-lg">Corpus alignment and semantic extraction.</p>
                      </div>
                      <div className="grid grid-cols-2 md:grid-cols-4 gap-3 mb-8">
                          {[
                              ['Texts', dashboard.manuscripts],
                              ['Glossary', dashboard.glossary],
                              ['Cards', dashboard.cards],
                              ['Weak Terms', dashboard.weak]
                          ].map(([label, value]) => (
                              <div key={label} className="border border-stone-800 bg-black/40 p-3 rounded-sm">
                                  <div className="text-[9px] uppercase tracking-widest text-stone-600 font-body">{label}</div>
                                  <div className="text-2xl text-stone-100 font-heading italic">{value}</div>
                              </div>
                          ))}
                      </div>
                      {recentHarvests.length > 0 && (
                          <div className="mb-8 border border-rose-900/30 bg-rose-950/20 p-4 rounded-sm">
                              <div className="flex items-center justify-between mb-3">
                                  <div className="text-[10px] uppercase tracking-widest text-rose-500 font-body flex items-center gap-2"><BrainCircuit className="w-4 h-4" /> Recently Harvested</div>
                                  <button onClick={() => setCurrentAppView('pain')} className="text-[10px] uppercase tracking-widest text-stone-500 hover:text-rose-400">Review in PAIN</button>
                              </div>
                              <div className="flex flex-wrap gap-2">
                                  {recentHarvests.map(item => <span key={item.term} className="px-2 py-1 border border-stone-800 bg-black/40 rounded-sm text-sm font-cn text-stone-300">{item.term}</span>)}
                              </div>
                          </div>
                      )}
                      
                      <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-6 md:gap-8 w-full">
                          {library.map(manuscript => (
                              <div key={manuscript.id} onClick={() => setActiveManuscriptId(manuscript.id)} className="group bg-zinc-950/50 border border-stone-800 p-6 md:p-8 hover:border-rose-900 hover:bg-black/80 transition-all cursor-pointer relative overflow-hidden shadow-lg hover:shadow-rose-900/20 w-full break-words">
                                  <div className="absolute top-0 left-0 w-full h-1 bg-stone-800 group-hover:bg-rose-800 transition-colors"></div>
                                  <div className="absolute top-4 right-4 opacity-100 sm:opacity-0 group-hover:opacity-100 transition-opacity z-20"><button onClick={(e) => deleteManuscript(manuscript.id, e)} className="text-stone-600 hover:text-rose-600 p-2"><Trash2 className="w-4 h-4"/></button></div>
                                  <div className="flex justify-between items-start mb-4 pr-8"><span className="px-2 py-1 bg-stone-900/50 text-stone-400 border border-stone-800 rounded-sm text-[10px] uppercase tracking-widest font-body group-hover:text-rose-400 max-w-[60%] truncate">{manuscript.category}</span><span className="text-[10px] font-body text-stone-600 shrink-0">{new Date(manuscript.date).toLocaleDateString()}</span></div>
                                  <h3 className="font-heading text-xl md:text-2xl text-stone-200 mb-2 group-hover:text-rose-500 transition-colors line-clamp-2">{manuscript.title}</h3>
                                  <div className="h-px w-12 bg-stone-800 my-4 group-hover:w-full transition-all duration-700"></div>
                                  <p className="font-cn text-stone-500 text-xs md:text-sm line-clamp-3 leading-relaxed group-hover:text-stone-400 break-words">{manuscript.content[0]?.sc || "No content preview."}</p>
                              </div>
                          ))}
                          <div onClick={() => setShowPasteModal(true)} className="border border-dashed border-stone-800 bg-zinc-950/20 p-6 md:p-8 flex flex-col items-center justify-center gap-4 text-stone-600 hover:text-stone-300 hover:border-stone-500 transition-all cursor-pointer min-h-[200px] md:min-h-[250px] w-full">
                              <Plus className="w-8 h-8 opacity-50" /><span className="font-body text-[10px] md:text-xs uppercase tracking-widest text-center">Inscribe New Text</span>
                          </div>
                      </div>
                  </div>
              )}

              {activeManuscript && (
                  <div className="relative z-10 max-w-7xl mx-auto transition-all duration-500 animate-in fade-in slide-in-from-bottom-4 w-full">
                      <div className="mb-8 md:mb-12 text-center border-b border-stone-800 pb-6 md:pb-8 mt-4 md:mt-8 relative px-4">
                          <button onClick={() => setActiveManuscriptId(null)} className="absolute left-0 top-0 md:top-2 flex items-center gap-1 md:gap-2 text-stone-500 hover:text-rose-500 font-body text-[10px] md:text-xs uppercase tracking-widest"><ChevronLeft className="w-4 h-4"/> Back</button>
                          <h2 className="font-heading text-3xl md:text-5xl mb-2 md:mb-4 text-stone-100 drop-shadow-xl font-semibold break-words mt-8 md:mt-0">{activeManuscript.title}</h2>
                          <div className="flex justify-center items-center gap-2 md:gap-4 text-[10px] md:text-xs tracking-widest font-body flex-wrap">
                          <span className="px-2 py-1 bg-amber-900/40 text-amber-200 border border-amber-900/50 rounded-sm flex items-center gap-2"><Scroll className="w-3 h-3 hidden sm:block" /> {activeManuscript.category}</span>
                          <span className="text-stone-600">•</span><span className="text-stone-400 font-body">Imported: {new Date(activeManuscript.date).toLocaleDateString()}</span>
                          </div>
                      </div>

                      <div className="space-y-8 md:space-y-10 w-full">
                          {data.map((segment) => (
                          <div key={segment.id} className={`group relative transition-all duration-500 ${mode === 'bilingual' ? 'flex flex-col md:grid md:grid-cols-2 gap-6 md:gap-12 items-baseline border-b border-stone-900 pb-8 md:pb-10 hover:border-rose-900/50 w-full' : 'flex flex-col items-center gap-4 md:gap-6 pb-8 md:pb-12 w-full'}`}>
                              <div className={`${mode === 'monolingual' ? 'text-center w-full max-w-2xl' : 'text-left md:text-right w-full'} font-cn text-2xl md:text-3xl leading-loose tracking-wide text-stone-300 break-words`}>
                                  {renderInteractiveText(segment.sc, segment.id)} <button type="button" style={{...classicalBtn,fontSize:12}} onClick={e=>{lookupReturnFocus.current=e.currentTarget;setSelection({text:segment.sc,segmentId:segment.id,start:0,end:segment.sc.length,grammar:true});setReaderPanelOpen(true);}}>Explain this sentence</button>
                              </div>
                              {mode === 'bilingual' && ( <div className="font-body text-lg md:text-xl text-stone-500 leading-relaxed italic border-l-2 border-stone-800 pl-4 md:pl-10 h-full flex items-center min-h-0 md:min-h-[40px] break-words w-full">{segment.en}</div> )}
                              {segmentAnnotations[segment.id] && (
                                  <div className="md:col-span-2 text-xs text-stone-500 border border-stone-900 bg-black/30 p-3 rounded-sm italic">
                                      {segmentAnnotations[segment.id]}
                                  </div>
                              )}
                          </div>
                          ))}
                      </div>
                      <div className="mt-16 md:mt-24 text-center text-stone-600 font-heading text-base md:text-lg italic pb-16 md:pb-24 w-full"><p className="flex justify-center items-center gap-2"><Flame className="w-3 h-3 md:w-4 md:h-4 text-rose-900" /> End of Fragment <Flame className="w-3 h-3 md:w-4 md:h-4 text-rose-900" /></p></div>
                  </div>
              )}
            </main>
          )}


          {/* ========================================================= */}
          {/* ================= HEMISPHERE R: PAIN ====================== */}
          {/* ========================================================= */}
          {currentAppView === 'pain' && (
             <div
                className="flex-1 flex flex-col items-center p-4 md:p-8 overflow-x-hidden overflow-y-auto z-10 relative w-full max-w-full"
                style={{ paddingBottom: activePainCard ? 'calc(7rem + env(safe-area-inset-bottom))' : 'calc(2rem + env(safe-area-inset-bottom))' }}
             >
                {!activePainCard && (
                <header className="mb-4 md:mb-6 text-center max-w-2xl w-full mt-4 md:mt-0 px-2">
                    <div className="flex items-center justify-center gap-2 md:gap-3 mb-2"><Flame className={`w-6 h-6 md:w-8 md:h-8 ${isDrillMode ? 'text-rose-600 animate-pulse' : 'text-stone-500'}`} /><h1 className="text-3xl md:text-5xl font-heading tracking-widest text-stone-100 font-bold italic break-words">The PAIN Engine</h1></div>
                    <div className="text-[10px] md:text-xs uppercase tracking-[0.2em] text-rose-800 font-bold mb-2 opacity-80 font-body">Pathological Acquisition of Intellectual Necrosis</div>
                </header>
                )}

                {!isDrillMode && !isReviewSession && (
                  <div className="w-full max-w-3xl mb-4 grid grid-cols-2 md:grid-cols-4 gap-3 z-10 relative">
                    {[
                      ['Due Today', dashboard.due],
                      ['New', dashboard.newCards],
                      ['Weak', dashboard.weak],
                      ['Accuracy', `${dashboard.accuracy}%`]
                    ].map(([label, value]) => (
                      <div key={label} className="border border-stone-800 bg-black/40 p-3 rounded-sm text-center">
                        <div className="text-[9px] uppercase tracking-widest text-stone-600 font-body">{label}</div>
                        <div className="text-2xl text-stone-100 font-heading italic">{value}</div>
                      </div>
                    ))}
                    <div className="col-span-2 md:col-span-4 border border-stone-800 bg-black/40 p-3 rounded-sm">
                      <div className="space-y-3">
                        <div className="grid grid-cols-1 sm:grid-cols-2 gap-2">
                          <button onClick={() => { setPainMode('recurring'); setReviewMode('due'); setIsReviewSession(false); }} className={`px-3 py-2 border rounded-sm text-[10px] uppercase tracking-widest ${painMode === 'recurring' ? 'border-emerald-800 bg-emerald-950/25 text-emerald-300' : 'border-stone-800 bg-stone-950 text-stone-500'}`}>Recurring Pain</button>
                          <button onClick={() => setPainMode('struggle')} className={`px-3 py-2 border rounded-sm text-[10px] uppercase tracking-widest ${painMode === 'struggle' ? 'border-rose-800 bg-rose-950/25 text-rose-300' : 'border-stone-800 bg-stone-950 text-stone-500'}`}>Struggle Session</button>
                        </div>
                        {painMode === 'recurring' ? (
                          <div className="space-y-3">
                            <div className="flex flex-wrap items-center justify-between gap-3">
                              <div className="flex items-center gap-2">
                                <span className="text-[10px] uppercase tracking-widest text-stone-500">Review</span>
                                <select value={reviewMode} onChange={e => { setReviewMode(e.target.value); setCurrentCardIndex(0); }} className="bg-black/50 border border-stone-800 text-stone-300 px-2 py-1 rounded-sm text-sm">
                                  <option value="due">Due Today</option>
                                  <option value="all">All Active Cards</option>
                                </select>
                              </div>
                              <button onClick={() => setShowCardBrowser(true)} className="px-3 py-1 border border-stone-800 bg-stone-900 text-stone-300 rounded-sm text-[10px] uppercase tracking-widest">Browse Cards</button>
                            </div>
                            <div className="flex flex-wrap gap-2">
                              {[
                                ['flash', 'Flash'],
                                ['mcq', 'MCQ'],
                                ['cloze', 'Cloze'],
                                ['nuance', 'Nuance'],
                                ['register', 'Register'],
                                ['mono', 'Mono']
                              ].map(([key, label]) => (
                                <label key={key} className={`px-2 py-1 border rounded-sm text-[10px] uppercase tracking-widest cursor-pointer ${drillConfig[key] ? 'border-emerald-900 text-emerald-400 bg-emerald-950/20' : 'border-stone-800 text-stone-600'}`}>
                                  <input type="checkbox" className="hidden" checked={drillConfig[key]} onChange={e => setDrillConfig(prev => ({ ...prev, [key]: e.target.checked }))} />
                                  {label}
                                </label>
                              ))}
                            </div>
                          </div>
                        ) : (
                          <div className="space-y-3">
                            <div className="flex flex-wrap items-center gap-2">
                              <span className="text-[10px] uppercase tracking-widest text-stone-500">Target</span>
                              <input type="number" min="1" max="200" value={drillConfig.limit} onChange={e => setDrillConfig(prev => ({ ...prev, limit: e.target.value }))} className="w-16 bg-black/50 border border-stone-800 text-stone-300 px-2 py-1 rounded-sm text-sm" title="Card limit" />
                              <select value={drillConfig.scope} onChange={e => setDrillConfig(prev => ({ ...prev, scope: e.target.value }))} className="bg-black/50 border border-stone-800 text-stone-300 px-2 py-1 rounded-sm text-sm">
                                <option value="due">Due today</option>
                                <option value="weak">Weak</option>
                                <option value="difficult">Difficult</option>
                                <option value="new">New cards</option>
                                <option value="tag">By tag</option>
                                <option value="all">All active</option>
                              </select>
                              {drillConfig.scope === 'tag' && (
                                <select value={drillConfig.tag} onChange={e => setDrillConfig(prev => ({ ...prev, tag: e.target.value }))} className="bg-black/50 border border-stone-800 text-stone-300 px-2 py-1 rounded-sm text-sm max-w-[180px]">
                                  {cardTags.map(tag => <option key={tag} value={tag}>{tag}</option>)}
                                </select>
                              )}
                              <button onClick={() => setShowCardBrowser(true)} className="px-3 py-1 border border-stone-800 bg-stone-900 text-stone-300 rounded-sm text-[10px] uppercase tracking-widest">Browse Cards</button>
                            </div>
                            <div className="flex flex-wrap gap-2">
                              {[
                                ['flash', 'Flash'],
                                ['mcq', 'MCQ'],
                                ['cloze', 'Cloze'],
                                ['nuance', 'Nuance'],
                                ['register', 'Register'],
                                ['mono', 'Mono']
                              ].map(([key, label]) => (
                                <label key={key} className={`px-2 py-1 border rounded-sm text-[10px] uppercase tracking-widest cursor-pointer ${drillConfig[key] ? 'border-rose-900 text-rose-400 bg-rose-950/20' : 'border-stone-800 text-stone-600'}`}>
                                  <input type="checkbox" className="hidden" checked={drillConfig[key]} onChange={e => setDrillConfig(prev => ({ ...prev, [key]: e.target.checked }))} />
                                  {label}
                                </label>
                              ))}
                            </div>
                          </div>
                        )}
                      </div>
                    </div>
                  </div>
                )}

                <div className={`w-full max-w-lg mb-6 md:mb-8 flex flex-wrap gap-3 justify-between items-center p-3 md:p-4 rounded-sm shadow-2xl border transition-all z-10 relative ${isDrillMode ? 'bg-rose-950/20 border-rose-900/50' : 'bg-black/40 border-stone-800'}`}>
                    <div className="flex items-center gap-2 md:gap-3">
                        {(painMode === 'struggle' || isDrillMode) && (
                          <button onClick={isDrillMode ? exitPainSession : startConfiguredDrillMode} disabled={calculateQueueSize() === 0 && !isDrillMode} className={`flex items-center gap-1 md:gap-2 px-4 md:px-6 py-2 text-[10px] md:text-xs font-bold font-body uppercase tracking-wider transition-all coffin-btn ${isDrillMode ? 'bg-rose-800 text-white hover:bg-rose-700' : 'bg-stone-800 text-stone-400 hover:bg-rose-900/50'}`}>
                              <Flame className={`w-3 h-3 hidden sm:block ${isDrillMode ? 'fill-current' : ''}`} />{isDrillMode ? `Stop Struggle` : `Start Struggle (${calculateQueueSize()})`}
                          </button>
                        )}
                        {(painMode === 'recurring' || isReviewSession) && !isDrillMode && (
                          <button onClick={isReviewSession ? exitPainSession : startRecurringPain} disabled={(recurringPromptCount === 0 && !isReviewSession) || isStartingReview} className={`flex items-center gap-1 md:gap-2 px-4 md:px-6 py-2 text-[10px] md:text-xs font-bold font-body uppercase tracking-wider transition-all coffin-btn ${isReviewSession ? 'bg-emerald-800 text-white hover:bg-emerald-700' : 'bg-stone-800 text-stone-400 hover:bg-emerald-900/50'} disabled:opacity-60`}>
                              <RefreshCw className={`w-3 h-3 hidden sm:block ${isStartingReview ? 'animate-spin' : ''}`} />{isReviewSession ? `Stop Recurring` : isStartingReview ? 'Starting...' : `Start Recurring (${recurringPromptCount})`}
                          </button>
                        )}
                        <button onClick={() => setAutoPlayAudio(!autoPlayAudio)} className={`flex items-center gap-1.5 px-2 md:px-4 py-2 transition-all ${autoPlayAudio ? 'text-rose-400' : 'text-stone-600'}`} title="Auto-Audio">{autoPlayAudio ? <Volume2 className="w-4 h-4" /> : <VolumeX className="w-4 h-4" />}</button>
                    </div>
                    {!isDrillMode && !isReviewSession && (
                        <>
                        <div className="flex flex-wrap gap-2 w-full">
                            <select value={voiceSettings.voiceURI} onChange={e => setVoiceSettings(prev => ({ ...prev, voiceURI: e.target.value }))} className="bg-black/50 border border-stone-800 text-stone-400 px-2 py-1 rounded-sm text-[10px] max-w-[220px]">
                                <option value="">System Chinese Voice</option>
                                {availableVoices.map(voice => <option key={voice.voiceURI} value={voice.voiceURI}>{voice.name} ({voice.lang})</option>)}
                            </select>
                            <label className="flex items-center gap-2 text-[10px] uppercase tracking-widest text-stone-500">
                                Rate
                                <input type="range" min="0.5" max="1.2" step="0.05" value={voiceSettings.rate} onChange={e => setVoiceSettings(prev => ({ ...prev, rate: e.target.value }))} />
                            </label>
                        </div>
                        <div className="flex items-center gap-1 md:gap-2 w-full sm:w-auto mt-2 sm:mt-0 justify-end">
                            <Filter className="w-3 h-3 text-stone-500 hidden sm:block" />
                            <select value={selectedCategory} onChange={(e) => { setSelectedCategory(e.target.value); setCurrentCardIndex(0); setIsFlipped(false); }} className="bg-stone-900 sm:bg-transparent border border-stone-800 sm:border-none text-[10px] md:text-xs text-stone-400 focus:ring-0 cursor-pointer hover:text-rose-400 outline-none font-body tracking-wide uppercase p-1 sm:p-0 w-full sm:w-auto max-w-[150px] truncate">
                                <option value="All">All Categories</option>
                                {[...new Set(cards.map(c => c.category))].sort().map(cat => <option key={cat} value={cat}>{cat}</option>)}
                            </select>
                        </div>
                        <div className="w-full text-center text-[9px] md:text-[10px] text-stone-600 mt-1 md:mt-2 font-body uppercase">{painMode === 'recurring' ? `Recurring Pain: ${recurringPromptCount} prompts from ${reviewCards.length} cards` : `Struggle Session: ${calculateQueueSize()} prompts ready`}</div>
                        </>
                    )}
                </div>

                {/* PAIN CARDS / FEEDBACK */}
                {(sessionCompleted || (isDrillMode && drillQueue.length === 0 && !loading && !activePainCard)) ? (
                    <div className="text-center py-8 md:py-12 px-4 border border-rose-900/50 rounded-sm bg-black/60 max-w-md w-full animate-in zoom-in backdrop-blur-sm z-10 relative">
                        <CheckCircle className="w-12 h-12 md:w-16 md:h-16 text-rose-600 mx-auto mb-4" />
                        <h3 className="text-2xl md:text-3xl font-heading text-rose-500 mb-2 tracking-widest font-bold italic">You are now eloquent.</h3>
                        <p className="text-rose-400 mb-6 font-body italic text-sm md:text-lg">Try not to be insufferable.</p>
                        {sessionReport && (
                            <div className="grid grid-cols-2 gap-2 mb-6 text-left">
                                {[
                                    ['Correct', sessionReport.correct],
                                    ['Again', sessionReport.incorrect],
                                    ['Skipped', sessionReport.skipped],
                                    ['Mastered', sessionReport.mastered]
                                ].map(([label, value]) => (
                                    <div key={label} className="border border-stone-800 bg-black/40 p-2 rounded-sm">
                                        <div className="text-[9px] uppercase tracking-widest text-stone-600">{label}</div>
                                        <div className="text-xl text-stone-100 font-heading">{value}</div>
                                    </div>
                                ))}
                                {sessionReport.missed.length > 0 && (
                                    <div className="col-span-2 border border-rose-900/40 bg-rose-950/20 p-2 rounded-sm">
                                        <div className="text-[9px] uppercase tracking-widest text-rose-500 mb-1">Review again</div>
                                        <div className="flex flex-wrap gap-1">{sessionReport.missed.map(item => <span key={item.hanzi} className="px-2 py-1 border border-stone-800 rounded-sm font-cn text-stone-300">{item.hanzi}</span>)}</div>
                                    </div>
                                )}
                            </div>
                        )}
                        <button onClick={exitPainSession} className="bg-stone-800 text-stone-300 px-6 md:px-8 py-2 text-[10px] md:text-xs font-body uppercase tracking-widest hover:bg-rose-900 transition-colors shadow-lg">Return to Deck</button>
                    </div>
                ) : (!isDrillMode && painMode === 'recurring' && !isReviewSession) ? (
                    <div className="text-center py-8 md:py-12 px-4 border border-emerald-900/40 rounded-sm bg-black/60 max-w-md w-full animate-in zoom-in backdrop-blur-sm z-10 relative">
                        <RefreshCw className="w-12 h-12 md:w-16 md:h-16 text-emerald-500 mx-auto mb-4" />
                        <h3 className="text-2xl md:text-3xl font-heading text-emerald-400 mb-2 tracking-widest font-bold italic">Recurring Pain</h3>
                        <p className="text-stone-500 mb-6 font-body italic text-sm md:text-lg">Choose due cards or all active cards above, then begin the spaced-repetition review session.</p>
                        <button onClick={startRecurringPain} disabled={recurringPromptCount === 0 || isStartingReview} className="bg-emerald-950/40 border border-emerald-800 text-emerald-200 px-6 md:px-8 py-2 text-[10px] md:text-xs font-body uppercase tracking-widest hover:bg-emerald-900 transition-colors shadow-lg disabled:opacity-40">{isStartingReview ? 'Starting Recurring...' : `Start Recurring (${recurringPromptCount})`}</button>
                    </div>
                ) : (!isDrillMode && painMode === 'struggle') ? (
                    <div className="text-center py-8 md:py-12 px-4 border border-rose-900/40 rounded-sm bg-black/60 max-w-md w-full animate-in zoom-in backdrop-blur-sm z-10 relative">
                        <Flame className="w-12 h-12 md:w-16 md:h-16 text-rose-600 mx-auto mb-4" />
                        <h3 className="text-2xl md:text-3xl font-heading text-rose-400 mb-2 tracking-widest font-bold italic">Struggle Session</h3>
                        <p className="text-stone-500 mb-6 font-body italic text-sm md:text-lg">Choose a target above, then start a focused drill. Results still update Recurring Pain intervals.</p>
                        <button onClick={startConfiguredDrillMode} disabled={calculateQueueSize() === 0} className="bg-rose-900/50 border border-rose-800 text-rose-200 px-6 md:px-8 py-2 text-[10px] md:text-xs font-body uppercase tracking-widest hover:bg-rose-800 transition-colors shadow-lg disabled:opacity-40">Start Struggle ({calculateQueueSize()})</button>
                    </div>
                ) : (!loading && cards.length > 0 && reviewCards.length === 0 && reviewMode === 'due') ? (
                    <div className="text-center py-8 md:py-12 px-4 border border-emerald-900/30 rounded-sm bg-black/60 max-w-md w-full animate-in zoom-in backdrop-blur-sm z-10 relative">
                        <CheckCircle className="w-12 h-12 md:w-16 md:h-16 text-emerald-500 mx-auto mb-4" />
                        <h3 className="text-2xl md:text-3xl font-heading text-emerald-400 mb-2 tracking-widest font-bold italic">No reviews due today.</h3>
                        <p className="text-stone-500 mb-6 font-body italic text-sm md:text-lg">Switch to All Cards or start a custom drill if you want more pain.</p>
                        <button onClick={() => setReviewMode('all')} className="bg-stone-800 text-stone-300 px-6 md:px-8 py-2 text-[10px] md:text-xs font-body uppercase tracking-widest hover:bg-rose-900 transition-colors shadow-lg">Show All Cards</button>
                    </div>
                ) : (!loading && cards.length > 0 && filteredCards.length === 0) ? (
                    <div className="text-center py-8 md:py-12 px-4 border border-emerald-900/30 rounded-sm bg-black/60 max-w-md w-full animate-in zoom-in backdrop-blur-sm z-10 relative">
                        <Award className="w-12 h-12 md:w-16 md:h-16 text-emerald-700 mx-auto mb-4" />
                        <h3 className="text-2xl md:text-3xl font-heading text-emerald-600 tracking-widest font-bold italic">All Words Mastered</h3>
                        <p className="text-stone-500 mb-6 font-body italic text-sm md:text-lg">The deck is conquered. Inject more pain from the Athenaeum.</p>
                    </div>
                ) : (!loading && cards.length === 0) ? (
                    <div className="text-center py-8 md:py-12 px-4 border border-stone-800 rounded-sm bg-black/60 max-w-md w-full backdrop-blur-sm z-10 relative">
                        <BrainCircuit className="w-10 h-10 md:w-12 md:h-12 text-stone-600 mx-auto mb-4" />
                        <h3 className="text-2xl md:text-3xl font-heading text-stone-300 tracking-widest font-bold italic">Neural Schema Empty</h3>
                        <p className="text-stone-500 mb-6 font-body italic text-sm md:text-lg">Inject vocabulary directly from the Reader or upload a batch.</p>
                        <button onClick={() => setCurrentAppView('reader')} className="inline-flex items-center gap-2 bg-rose-900 text-white px-4 md:px-6 py-2 text-[10px] md:text-xs font-body uppercase tracking-widest hover:bg-rose-800 transition-colors"><Scroll className="w-3 h-3 md:w-4 md:h-4" />Go to Athenaeum</button>
                    </div>
                ) : activePainCard ? (
                    <>
                    {nuanceFeedback && !isMcq && (
                        <div className={`absolute top-1/4 left-1/2 -translate-x-1/2 z-50 p-4 md:p-6 rounded-sm shadow-2xl max-w-[90vw] md:max-w-sm w-full text-center animate-in fade-in zoom-in border ${nuanceFeedback.type === 'correct' ? 'bg-emerald-950/95 border-emerald-600' : 'bg-red-950/95 border-rose-600'}`}>
                            {nuanceFeedback.type === 'correct' ? <CheckCircle className="w-10 h-10 md:w-12 md:h-12 text-emerald-500 mx-auto mb-2" /> : <AlertTriangle className="w-10 h-10 md:w-12 md:h-12 text-rose-600 mx-auto mb-2" />}
                            <h4 className={`text-lg md:text-xl font-heading italic mb-2 font-bold ${nuanceFeedback.type === 'correct' ? 'text-emerald-400' : 'text-rose-500'}`}>{nuanceFeedback.type === 'correct' ? 'Correct' : 'Incorrect Nuance'}</h4>
                            <p className="text-stone-200 font-body italic text-base md:text-lg leading-relaxed break-words">{nuanceFeedback.text}</p>
                        </div>
                    )}
                    
                    {/* FLASHCARD CORE */}
                    <div
                        className="w-full max-w-md perspective-1000 relative group mb-2 overflow-visible z-10"
                        style={{ height: 'min(620px, calc(100dvh - 230px))', minHeight: '360px' }}
                    >
                        <div className={`relative w-full h-full transition-all duration-500 preserve-3d cursor-pointer shadow-2xl rounded-sm ${isFlipped && !isMcq ? 'rotate-y-180' : ''}`} onClick={() => !isMcq && setIsFlipped(!isFlipped)}>
                            
                            {/* Front */}
                            <div
                                className={`absolute w-full h-full backface-hidden rounded-sm border p-4 md:p-6 flex flex-col justify-between items-center text-center transition-colors z-10 overflow-y-auto custom-scrollbar ${isDrillMode ? 'bg-black/95 backdrop-blur-md border-rose-900/50' : 'bg-black/80 backdrop-blur-md border-stone-800 hover:border-rose-900/50'}`}
                                style={{ touchAction: 'pan-y', WebkitOverflowScrolling: 'touch' }}
                            >
                                
                                {/* Watermark Front */}
                                {activeEffect.text && (
                                   <div className="absolute inset-0 flex items-center justify-center pointer-events-none overflow-hidden z-0">
                                      <div className={`text-4xl md:text-6xl font-gothic uppercase tracking-widest text-center rotate-[-25deg] select-none opacity-20 md:opacity-30 font-bold w-[150%] ${activeEffect.bgClass || 'text-stone-800'}`}>
                                         {activeEffect.text}
                                      </div>
                                   </div>
                                )}

                                <div className="w-full flex justify-between items-start z-10 shrink-0">
                                    <div className={`text-[8px] md:text-[10px] font-body uppercase tracking-wider px-2 py-1 rounded-sm border ${getCategoryColor(activePainCard.category)} flex items-center max-w-[60%] truncate`}>
                                        {isNuance ? <Scale className="w-3 h-3 mr-1 shrink-0" /> : isRegister ? <Scroll className="w-3 h-3 mr-1 shrink-0" /> : isMonoDef ? <Languages className="w-3 h-3 mr-1 shrink-0" /> : isCloze ? <BrainCircuit className="w-3 h-3 mr-1 shrink-0" /> : null}
                                        <span className="truncate">{isNuance ? 'Nuance Check' : isRegister ? 'Register Tag' : isMonoDef ? 'Mono Definition' : isCloze ? 'Cloze Test' : isMcq ? 'Multiple Choice' : activePainCard.category}</span>
                                    </div>
                                    <div className="flex items-center gap-1 md:gap-2 shrink-0">
                                        <div className="flex items-center gap-1 bg-black/60 rounded-sm px-1.5 md:px-2 py-1 border border-stone-800 z-20">
                                            <span className="text-[9px] md:text-[10px] font-body text-stone-300 mr-1">Streak:</span> 
                                            <span className={`text-[9px] md:text-[10px] font-body font-bold ${activePainCard.streak > 0 ? 'text-emerald-400' : activePainCard.streak < 0 ? 'text-rose-400' : 'text-stone-400'}`}>{activePainCard.streak || 0}</span>
                                        </div>
                                        <div className="hidden sm:flex items-center gap-1 bg-black/60 rounded-sm px-2 py-1 border border-stone-800 text-[9px] text-stone-500">
                                            Due {activePainCard.dueDate || todayKey()} · Ease {(activePainCard.ease || 2.5).toFixed(2)}
                                        </div>
                                        {!isDrillMode && (<button onClick={(e) => { e.stopPropagation(); setEditingCard({ ...activePainCard, tags: (activePainCard.tags || []).join(', ') }); }} className="text-stone-600 hover:text-emerald-400 p-1"><Feather className="w-3 h-3 md:w-4 md:h-4" /></button>)}
                                        {!isDrillMode && (<button onClick={handlePainDelete} className="text-stone-600 hover:text-red-500 p-1"><Trash2 className="w-3 h-3 md:w-4 md:h-4" /></button>)}
                                    </div>
                                </div>

                                <div className="flex flex-col gap-2 w-full animate-in fade-in zoom-in duration-300 items-center justify-center flex-grow z-10 py-4">
                                    {isCloze || isNuance ? (
                                        <div className="flex flex-col items-center gap-2 md:gap-4 w-full">
                                            <h2 className={`text-xl sm:text-3xl md:text-4xl font-cn leading-tight px-2 md:px-4 break-words break-all w-full ${cardStyle.className}`} style={cardStyle.style}>
                                                {renderClozeSentence(activePainCard.example, activePainCard.clozeTarget || activePainCard.hanzi, true)}
                                            </h2>
                                            {isCloze && <p className="text-sm md:text-lg text-stone-400 font-body italic break-words w-full">{activePainCard.example_meaning}</p>}
                                        </div>
                                    ) : isRegister ? (
                                        <div className="flex flex-col items-center gap-2 w-full">
                                            <h2 className={`text-4xl sm:text-5xl md:text-7xl font-cn tracking-wide leading-tight break-words w-full ${cardStyle.className}`} style={cardStyle.style}>
                                                {script === 'TC' ? contextConvert(activePainCard.hanzi) : activePainCard.hanzi}
                                            </h2>
                                            {activePainCard.pinyin && <p className="text-lg md:text-2xl text-stone-400 font-body break-words w-full">{activePainCard.pinyin}</p>}
                                            {activePainCard.meaning && <p className="text-sm md:text-lg text-stone-300 font-body italic leading-relaxed break-words w-full">{activePainCard.meaning}</p>}
                                        </div>
                                    ) : isMonoDef ? (
                                        <h2 className={`text-4xl sm:text-5xl md:text-7xl font-cn tracking-wide leading-tight break-words w-full ${cardStyle.className}`} style={cardStyle.style}>
                                            {script === 'TC' ? contextConvert(activePainCard.hanzi) : activePainCard.hanzi}
                                        </h2>
                                    ) : (
                                        <h2 className={`text-4xl sm:text-5xl md:text-7xl font-cn tracking-wide leading-tight break-words w-full ${cardStyle.className}`} style={cardStyle.style}>
                                            {isMcq ? (script === 'TC' ? contextConvert(activePainCard.hanzi) : activePainCard.hanzi) : (isReverse ? activePainCard.meaning : (script === 'TC' ? contextConvert(activePainCard.hanzi) : activePainCard.hanzi))}
                                        </h2>
                                    )}

                                    {isMcq ? (
                                        <div className="w-full mt-4 space-y-3">
                                            <div className="w-full grid grid-cols-1 sm:grid-cols-2 gap-2 md:gap-3">
                                                {activePainCard._options && activePainCard._options.map((option, idx) => {
                                                    let btnClass = "bg-stone-900/90 hover:bg-rose-900/40 border border-stone-800 hover:border-rose-700 text-stone-300 opacity-95";
                                                    const isCorrect = (activePainCard._type === 'mcq-register' ? normalizeRegister(option.value || option.label) === getCardRegister(activePainCard) : (!option.isDistractor && option.id === activePainCard.id));
                                                    
                                                    if (mcqFeedback) {
                                                        const optionId = option.id || option.value || option.label;
                                                        const selectedIsThis = optionId === mcqFeedback.selectedId;
                                                        if (isCorrect) btnClass = "bg-emerald-900/90 border-emerald-500 text-emerald-200 shadow-[0_0_10px_rgba(16,185,129,0.3)]";
                                                        else if (selectedIsThis && !mcqFeedback.isCorrect) btnClass = "bg-red-950/90 border-red-600 text-red-200 shake shadow-[0_0_10px_rgba(220,38,38,0.3)]";
                                                        else btnClass = "opacity-30 border border-stone-900 bg-black";
                                                    }

                                                    const optionText = isCloze ? option.hanzi : isNuance ? option.hanzi : isRegister ? option.label : isMonoDef ? option.definition_cn : option.meaning;
                                                    const displayOptionText = (script === 'TC' && (isCloze || isNuance || isMonoDef)) ? contextConvert(optionText) : optionText;
                                                    const optionFontClass = (isCloze || isNuance || isMonoDef) ? 'font-cn' : 'font-body';

                                                    return (
                                                        <button key={idx} onClick={(e) => {e.stopPropagation(); handleMcqSelect(option);}} disabled={!!mcqFeedback} className={`${btnClass} p-2 md:p-3 rounded-sm text-xs md:text-sm transition-all duration-300 flex items-center justify-center relative group min-h-[44px]`}>
                                                            <span className="absolute left-2 opacity-30 text-[9px] md:text-xs font-bold font-body hidden sm:block">{idx === 0 ? 'Z' : idx === 1 ? 'X' : idx === 2 ? 'C' : 'V'}</span>
                                                            <span className={`font-medium text-center break-words w-full px-4 ${optionFontClass}`}>{displayOptionText}</span>
                                                            {mcqFeedback && isCorrect && <CheckCircle className="absolute right-2 w-4 h-4 text-emerald-300" />}
                                                            {mcqFeedback && !isCorrect && ((option.id || option.value || option.label) === mcqFeedback.selectedId) && <XCircle className="absolute right-2 w-4 h-4 text-red-300" />}
                                                        </button>
                                                    );
                                                })}
                                            </div>
                                            {mcqFeedback && (
                                                <div className={`border p-2 rounded-sm text-xs md:text-sm font-body ${mcqFeedback.isCorrect ? 'border-emerald-900/40 bg-emerald-950/25 text-emerald-300' : 'border-rose-900/40 bg-rose-950/20 text-rose-200'}`}>
                                                    <div className="flex items-center justify-center gap-2">
                                                        {mcqFeedback.isCorrect ? <CheckCircle className="w-4 h-4 text-emerald-300" /> : <XCircle className="w-4 h-4 text-rose-300" />}
                                                        <span>{mcqFeedback.isCorrect ? 'Correct' : 'Correct answer:'}</span>
                                                        <span className={(isCloze || isNuance || isMonoDef) ? 'font-cn text-stone-100' : 'text-stone-100'}>{mcqFeedback.correctLabel}</span>
                                                    </div>
                                                    {nuanceFeedback?.text && <p className="mt-1 text-stone-400 italic leading-relaxed">{nuanceFeedback.text}</p>}
                                                </div>
                                            )}
                                        </div>
                                    ) : (
                                        <>
                                            {!isReverse && (<button onClick={(e) => handleSpeak(activePainCard.hanzi, e)} className={`flex items-center gap-2 px-3 py-1 rounded-sm text-sm transition-all mt-2 shrink-0 ${isSpeaking ? 'bg-rose-900/50 text-rose-300 ring-1 ring-rose-700' : 'bg-stone-900 text-stone-500 hover:bg-stone-800'}`}><Volume2 className="w-4 h-4" /></button>)}
                                            <p className={`text-lg md:text-xl font-light font-body mt-1 md:mt-2 mb-2 md:mb-4 break-words w-full ${isDrillMode ? 'text-stone-400' : 'text-stone-500'}`}>{isReverse ? '' : activePainCard.pinyin}</p>
                                            {activePainCard.example && (
                                                <div className="mt-2 w-full text-xs md:text-sm p-2 md:p-3 rounded-sm text-left bg-black/50 border border-stone-800">
                                                    <div className="flex items-start gap-1 md:gap-2"><Quote className="w-3 h-3 md:w-4 md:h-4 flex-shrink-0 mt-1 text-stone-600" /><div className="flex-grow min-w-0"><p className="text-stone-300 font-cn text-base md:text-lg break-words break-all">{renderClozeSentence(activePainCard.example, activePainCard.clozeTarget || activePainCard.hanzi, false)}</p></div><button onClick={(e) => handleSpeak(activePainCard.example, e)} className="p-1 text-stone-600 hover:text-stone-300 shrink-0"><Volume2 className="w-3 h-3" /></button></div>
                                                    {!isReverse && activePainCard.example_meaning && (<p className="mt-1 md:mt-2 ml-4 md:ml-6 text-[10px] md:text-sm italic text-stone-500 font-body break-words">{activePainCard.example_meaning}</p>)}
                                                </div>
                                            )}
                                        </>
                                    )}
                                </div>
                                {!isMcq && (<div className="text-[9px] md:text-[10px] font-body uppercase tracking-widest text-stone-600 mt-auto z-10 shrink-0"><RefreshCw className="w-3 h-3 inline mr-1" /><span className="hidden sm:inline">Space to flip</span><span className="sm:hidden">Tap to flip</span></div>)}
                            </div>

                            {/* Back */}
                            <div
                                className={`absolute w-full h-full backface-hidden rounded-sm border p-4 md:p-6 flex flex-col justify-between items-center text-center rotate-y-180 z-10 overflow-y-auto custom-scrollbar ${isDrillMode ? 'bg-black/95 backdrop-blur-md border-rose-900/50' : 'bg-black/80 backdrop-blur-md border-stone-800'}`}
                                style={{ touchAction: 'pan-y', WebkitOverflowScrolling: 'touch' }}
                            >
                                
                                {/* Watermark Back */}
                                {activeEffect.text && (
                                   <div className="absolute inset-0 flex items-center justify-center pointer-events-none overflow-hidden z-0">
                                      <div className={`text-4xl md:text-6xl font-gothic uppercase tracking-widest text-center rotate-[-25deg] select-none opacity-20 md:opacity-30 font-bold w-[150%] ${activeEffect.bgClass || 'text-stone-800'}`}>
                                         {activeEffect.text}
                                      </div>
                                   </div>
                                )}

                                <div className="flex flex-col gap-1 md:gap-2 w-full justify-center items-center flex-grow z-10 pt-4 md:pt-8">
                                    <h3 className={`text-3xl sm:text-4xl font-bold font-cn tracking-wide break-words w-full px-2 ${cardStyle.className}`} style={cardStyle.style}>
                                        {isReverse ? (script === 'TC' ? contextConvert(activePainCard.hanzi) : activePainCard.hanzi) : activePainCard.meaning}
                                    </h3>
                                    {isReverse && (<p className="text-lg md:text-xl font-body text-rose-400 mb-1 md:mb-2 break-words">{activePainCard.pinyin}</p>)}
                                    {isReverse && (<button onClick={(e) => handleSpeak(activePainCard.hanzi, e)} className="inline-flex items-center gap-2 px-3 py-1 rounded-sm bg-stone-800 text-stone-400 hover:bg-stone-700 mb-2 md:mb-4 shrink-0"><Volume2 className="w-3 h-3 md:w-4 md:h-4" /></button>)}
                                    <p className="leading-relaxed max-w-xs text-sm md:text-lg italic mb-2 md:mb-4 text-stone-400 font-body break-words">{activePainCard.notes}</p>
                                    {activePainCard.example && (
                                        <div className="w-full text-xs md:text-sm p-2 md:p-3 rounded-sm text-left bg-black/50 border border-stone-800">
                                            <div className="flex items-start gap-1 md:gap-2"><Quote className="w-3 h-3 md:w-4 md:h-4 mt-1 text-rose-700 shrink-0" /><div className="flex-grow min-w-0"><p className="text-stone-200 font-cn text-base md:text-lg break-words break-all">{script === 'TC' ? contextConvert(activePainCard.example) : activePainCard.example}</p></div><button onClick={(e) => handleSpeak(activePainCard.example, e)} className="p-1 text-stone-500 hover:text-white shrink-0"><Volume2 className="w-3 h-3" /></button></div>
                                            {!isReverse && activePainCard.example_meaning && (<p className="mt-1 md:mt-2 ml-4 md:ml-6 text-[10px] md:text-sm italic text-stone-500 font-body break-words">{activePainCard.example_meaning}</p>)}
                                        </div>
                                    )}
                                </div>
                            </div>
                        </div>
                    </div>

                    <div className="fixed left-0 right-0 bottom-0 z-50 bg-black/95 border-t border-stone-800 p-2 md:p-3" style={{ paddingBottom: 'calc(0.5rem + env(safe-area-inset-bottom))' }}>
                        {isMcq ? (
                            <div className="mx-auto w-full max-w-md grid grid-cols-3 gap-2">
                                <button onClick={skipActiveCard} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-stone-900 border border-stone-800 text-stone-400 hover:bg-stone-800"><SkipForward className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Skip</span></button>
                                <button onClick={markActiveCardKnown} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-blue-950/30 border border-blue-900 text-blue-400 hover:bg-blue-900/50"><Trophy className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Known</span></button>
                                <button onClick={continueAfterMcq} disabled={!mcqFeedback} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-rose-900/40 border border-rose-900 text-rose-300 hover:bg-rose-900 disabled:opacity-40"><ChevronRight className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">{mcqFeedback ? 'Continue' : 'Answer'}</span></button>
                                <div className="col-span-3 text-center text-[10px] md:text-xs font-body text-stone-500 whitespace-nowrap">{isDrillMode ? `${Math.max(0, initialQueueSize - drillQueue.length + 1)} / ${initialQueueSize || 1}` : `${currentCardIndex + 1} / ${activeReviewQueue.length}`}</div>
                            </div>
                        ) : isDrillMode ? (
                            <div className="mx-auto w-full max-w-md grid grid-cols-4 gap-2">
                                <button onClick={(e) => handleDrillAction('again', e)} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-stone-900 border border-stone-800 text-rose-400 hover:bg-rose-950"><RotateCcw className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Again</span></button>
                                <button onClick={(e) => handleDrillAction('right', e)} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-emerald-950/30 border border-emerald-900 text-emerald-400 hover:bg-emerald-900/50"><CheckCircle className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Right</span></button>
                                <button onClick={skipActiveCard} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-stone-900 border border-stone-800 text-stone-400 hover:bg-stone-800"><SkipForward className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Skip</span></button>
                                <button onClick={markActiveCardKnown} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-blue-950/30 border border-blue-900 text-blue-400 hover:bg-blue-900/50"><Trophy className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Known</span></button>
                                <div className="col-span-4 text-center text-[10px] md:text-xs font-body text-stone-500 whitespace-nowrap">{Math.max(0, initialQueueSize - drillQueue.length + 1)} / {initialQueueSize || 1}</div>
                            </div>
                        ) : (
                            <div className="mx-auto w-full max-w-md grid grid-cols-4 gap-2">
                                <button onClick={() => handlePainNext('incorrect')} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-red-950/30 border border-red-900 text-red-400 hover:bg-red-900/50"><XCircle className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Wrong</span></button>
                                <button onClick={() => handlePainNext('correct')} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-emerald-950/30 border border-emerald-900 text-emerald-400 hover:bg-emerald-900/50"><CheckCircle className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Right</span></button>
                                <button onClick={skipActiveCard} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-stone-900 border border-stone-800 text-stone-400 hover:bg-stone-800"><SkipForward className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Skip</span></button>
                                <button onClick={markActiveCardKnown} className="min-h-[50px] flex flex-col items-center justify-center rounded-sm bg-blue-950/30 border border-blue-900 text-blue-400 hover:bg-blue-900/50"><Trophy className="w-4 h-4 mb-1" /><span className="text-[9px] uppercase tracking-widest">Known</span></button>
                                <div className="col-span-4 text-center text-[10px] md:text-xs font-body text-stone-500 whitespace-nowrap">{currentCardIndex + 1} / {activeReviewQueue.length}</div>
                            </div>
                        )}
                    </div>
                    </>
                ) : null}
             </div>
          )}

          {/* ========================================================= */}
          {/* ===================== MODALS ============================ */}
          {/* ========================================================= */}

          {/* --- MANUAL MODAL (CODEX OF OPERATIONS) --- */}
          {showManualModal && (
            <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/90 backdrop-blur-sm animate-in fade-in duration-300 p-2 md:p-4">
               <div className="relative w-full max-w-4xl bg-zinc-950 border border-stone-800 shadow-2xl p-6 md:p-8 flex flex-col rounded-sm h-[90vh] overflow-hidden">
                  <div className="flex justify-between items-center mb-6 shrink-0">
                      <h3 className="font-heading text-2xl md:text-3xl text-stone-100 italic flex items-center gap-2"><Info className="w-5 h-5 md:w-6 md:h-6 text-rose-700"/> Codex of Operations</h3>
                      <button onClick={() => setShowManualModal(false)} className="text-stone-500 hover:text-rose-500 p-1"><X className="w-5 h-5 md:w-6 md:h-6"/></button>
                  </div>
                  
                  <div className="flex-1 overflow-y-auto custom-scrollbar pr-4 font-body text-stone-300 space-y-6">
                      
                      <section>
                          <h4 className="text-xl font-heading text-rose-500 border-b border-stone-800 pb-2 mb-3 italic">1. Hemisphere L: The Athenaeum</h4>
                          <p className="mb-2 leading-relaxed">The Athenaeum is the semantic extraction engine. It is designed for deep reading and corpus alignment. It does not train vocabulary; it isolates it.</p>
                          <ul className="list-disc pl-5 space-y-2 text-sm text-stone-400">
                              <li><strong className="text-stone-200">Scribe's Input (+):</strong> Upload a raw Chinese text or a 3-column TSV (`Simplified [TAB] Traditional [TAB] English`).</li>
                              <li><strong className="text-stone-200">Orthographic Unification (简/繁):</strong> Toggling script masks the text, but the underlying data point remains unified in Simplified.</li>
                              <li><strong className="text-stone-200">Harvest OOV (Ghost Icon):</strong> Extracts any word in the text that does not currently exist in your Glossary or PAIN schema. Perfect for pre-training a text.</li>
                              <li><strong className="text-stone-200">Lexical Chromatics:</strong> Words glow based on your PAIN Engine performance. Grey (Unknown), White (Glossary only), Blue (Untrained PAIN), Amber (Training), Red (Necrosis/Failing), Emerald (Rapture/Mastered).</li>
                          </ul>
                      </section>

                      <section>
                          <h4 className="text-xl font-heading text-rose-500 border-b border-stone-800 pb-2 mb-3 italic">2. Hemisphere R: The PAIN Engine</h4>
                          <p className="mb-2 leading-relaxed">Pathological Acquisition of Intellectual Necrosis. A spaced-repetition torture matrix built to permanently encode linguistic anomalies into your biological hardware.</p>
                          <ul className="list-disc pl-5 space-y-2 text-sm text-stone-400">
                              <li><strong className="text-stone-200">Continuous Fire:</strong> Holding down `W` (Wrong) or `R` (Right) overrides the OS debounce delay, executing the grading matrix 5 times a second for rapid reviewing.</li>
                              <li><strong className="text-stone-200">The Streak Gradient:</strong> Words are dynamically coloured. `0` is neutral stone. `-50` triggers a bloody red animation and removal. `+50` triggers an emerald divine glow and removal. Mistakes at `+50` pull the streak down incrementally.</li>
                              <li><strong className="text-stone-200">Drill Modes:</strong> Flashcards, MCQ, Cloze (Fill-in-the-blank), Nuance Checks, Register definitions, and Monolingual tracking.</li>
                          </ul>
                      </section>

                      <section>
                          <h4 className="text-xl font-heading text-rose-500 border-b border-stone-800 pb-2 mb-3 italic">3. The 11-Column PAIN Schema</h4>
                          <p className="mb-2 leading-relaxed text-sm text-stone-400">All uploads into the PAIN engine or the Athenaeum Glossary must adhere strictly to this TSV (Tab-Separated Values) format. Missing trailing columns are permitted, but order is absolute.</p>
                          <div className="bg-black/50 p-4 border border-stone-800 rounded-sm font-tech text-[10px] sm:text-xs text-stone-300 whitespace-pre-wrap">
                              1. Hanzi (Target Word) <br/>
                              2. Pinyin <br/>
                              3. Meaning (English) <br/>
                              4. Category (e.g., Politics, Lit) <br/>
                              5. Notes (Syntactic/Mnemonic) <br/>
                              6. Example Sentence (CN) <br/>
                              7. Example Translation (EN) <br/>
                              8. Distractors (Comma-separated) <br/>
                              9. Nuance Tip <br/>
                              10. Register (Formal, Colloquial, etc.) <br/>
                              11. Monolingual Def (CN)
                          </div>
                      </section>

                      <section>
                          <h4 className="text-xl font-heading text-rose-500 border-b border-stone-800 pb-2 mb-3 italic">4. Keyboard Mapping</h4>
                          <div className="grid grid-cols-1 sm:grid-cols-2 gap-2 text-sm text-stone-400">
                              <div><strong className="text-stone-200">Space / F</strong> : Flip Card</div>
                              <div><strong className="text-stone-200">W</strong> : Wrong / Again (Hold for continuous)</div>
                              <div><strong className="text-stone-200">R</strong> : Right (Hold for continuous)</div>
                              <div><strong className="text-stone-200">E</strong> : Immediate Mastery (+50)</div>
                              <div><strong className="text-stone-200">A / ←</strong> : Previous Card (Reader Mode)</div>
                              <div><strong className="text-stone-200">D / →</strong> : Next Card / Skip</div>
                              <div><strong className="text-stone-200">Z, X, C, V</strong> : Select MCQ Options (1-4)</div>
                              <div><strong className="text-stone-200">S</strong> : Speak Audio</div>
                          </div>
                      </section>

                  </div>
               </div>
            </div>
          )}

          {/* --- STATS MODAL --- */}
          {showStatsModal && (
            <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/90 backdrop-blur-sm animate-in fade-in duration-300 p-2 md:p-4">
               <div className="relative w-full max-w-4xl bg-zinc-950 border border-stone-800 shadow-2xl p-6 md:p-8 flex flex-col rounded-sm h-[90vh] overflow-hidden">
                  <div className="flex justify-between items-center mb-6 shrink-0">
                      <h3 className="font-heading text-2xl md:text-3xl text-stone-100 italic flex items-center gap-2"><Activity className="w-5 h-5 md:w-6 md:h-6 text-rose-700"/> Analytics & Surveillance</h3>
                      <button onClick={() => setShowStatsModal(false)} className="text-stone-500 hover:text-rose-500 p-1"><X className="w-5 h-5 md:w-6 md:h-6"/></button>
                  </div>

                  <div className="flex gap-2 mb-6 border-b border-stone-800 pb-4 shrink-0 overflow-x-auto custom-scrollbar">
                      {['1W', '1M', '3M', '6M', '1Y'].map(f => (
                          <button key={f} onClick={() => setStatsFilter(f)} className={`px-4 py-1 font-body text-xs tracking-widest transition-colors border rounded-sm shrink-0 ${statsFilter === f ? 'bg-rose-900/30 border-rose-800 text-rose-400' : 'border-stone-800 text-stone-500 hover:text-stone-300'}`}>
                              {f}
                          </button>
                      ))}
                  </div>

                  <div className="flex-1 overflow-y-auto custom-scrollbar pr-2">
                      {(() => {
                          const now = new Date();
                          let daysBack = 7;
                          if (statsFilter === '1M') daysBack = 30;
                          if (statsFilter === '3M') daysBack = 90;
                          if (statsFilter === '6M') daysBack = 180;
                          if (statsFilter === '1Y') daysBack = 365;

                          const startDate = new Date(now.getTime() - (daysBack * 24 * 60 * 60 * 1000)).toISOString().split('T')[0];
                          const filteredStats = activityData.filter(d => d.date >= startDate).sort((a, b) => a.date.localeCompare(b.date));

                          const chartData = [];
                          for(let i = daysBack - 1; i >= 0; i--) {
                              const dStr = new Date(now.getTime() - (i * 24 * 60 * 60 * 1000)).toISOString().split('T')[0];
                              const existing = filteredStats.find(s => s.date === dStr);
                              chartData.push(existing || { date: dStr, lookups: 0, injections: 0, reviews: 0, correct: 0, incorrect: 0, mastered: 0, necrosis: 0 });
                          }

                          const totalLookups = chartData.reduce((sum, d) => sum + (d.lookups || 0), 0);
                          const totalInjections = chartData.reduce((sum, d) => sum + (d.injections || 0), 0);
                          const totalReviews = chartData.reduce((sum, d) => sum + (d.reviews || 0), 0);
                          const totalCorrect = chartData.reduce((sum, d) => sum + (d.correct || 0), 0);
                          const totalIncorrect = chartData.reduce((sum, d) => sum + (d.incorrect || 0), 0);
                          const totalMastered = chartData.reduce((sum, d) => sum + (d.mastered || 0), 0);
                          const totalNecrosis = chartData.reduce((sum, d) => sum + (d.necrosis || 0), 0);
                          
                          const accuracy = totalReviews > 0 ? Math.round((totalCorrect / (totalCorrect + totalIncorrect || 1)) * 100) : 0;
                          const maxVolume = Math.max(...chartData.map(d => (d.lookups || 0) + (d.reviews || 0)), 1);

                          return (
                              <div className="space-y-8">
                                  <div className="grid grid-cols-2 md:grid-cols-4 gap-4">
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-stone-500 mb-1">Lookups (Athenaeum)</div>
                                          <div className="text-3xl font-heading text-stone-200">{totalLookups}</div>
                                      </div>
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-stone-500 mb-1">Injected into PAIN</div>
                                          <div className="text-3xl font-heading text-stone-200">{totalInjections}</div>
                                      </div>
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-stone-500 mb-1">Total Reviews</div>
                                          <div className="text-3xl font-heading text-stone-200">{totalReviews}</div>
                                      </div>
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-stone-500 mb-1">Accuracy</div>
                                          <div className="text-3xl font-heading text-emerald-400">{accuracy}%</div>
                                      </div>
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-emerald-600/80 mb-1">Sublimated (Mastered)</div>
                                          <div className="text-3xl font-heading text-emerald-500">{totalMastered}</div>
                                      </div>
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-red-600/80 mb-1">Necrosis (Failed)</div>
                                          <div className="text-3xl font-heading text-red-500">{totalNecrosis}</div>
                                      </div>
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-stone-500 mb-1">Correct Answers</div>
                                          <div className="text-3xl font-heading text-emerald-400/80">{totalCorrect}</div>
                                      </div>
                                      <div className="bg-black/50 border border-stone-800 p-4 rounded-sm">
                                          <div className="text-[10px] uppercase font-body text-stone-500 mb-1">Incorrect Answers</div>
                                          <div className="text-3xl font-heading text-red-400/80">{totalIncorrect}</div>
                                      </div>
                                  </div>

                                  <div>
                                      <h4 className="font-heading text-xl text-stone-300 italic mb-4">Activity Volume (Lookups & Reviews)</h4>
                                      <div className="h-48 md:h-64 flex items-end gap-[1px] mt-2 border-b border-l border-stone-800 pb-1 pl-1">
                                          {chartData.map(day => {
                                              const val = (day.lookups || 0) + (day.reviews || 0);
                                              const heightPct = (val / maxVolume) * 100;
                                              return (
                                                  <div key={day.date} className="flex-1 bg-stone-700/50 hover:bg-rose-800/80 transition-colors relative group min-w-[2px]" style={{ height: `${heightPct}%` }}>
                                                      <div className="absolute bottom-full mb-2 left-1/2 -translate-x-1/2 bg-black border border-stone-800 text-stone-300 text-[10px] px-2 py-1 rounded opacity-0 group-hover:opacity-100 pointer-events-none whitespace-nowrap z-50 font-body">
                                                          {day.date}: {val} Actions
                                                      </div>
                                                  </div>
                                              )
                                          })}
                                      </div>
                                      <div className="flex justify-between text-[10px] text-stone-600 font-body mt-2">
                                          <span>{startDate}</span>
                                          <span>Today</span>
                                      </div>
                                  </div>
                              </div>
                          );
                      })()}
                  </div>
               </div>
            </div>
          )}

          {/* --- READER: HARVEST OOV MODAL --- */}
          {showHarvestModal && currentAppView === 'reader' && (
            <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/90 backdrop-blur-sm animate-in fade-in duration-300 p-2 md:p-4">
               <div className="relative w-full max-w-lg bg-zinc-950 border border-stone-800 shadow-2xl p-6 md:p-8 flex flex-col rounded-sm">
                  <div className="flex justify-between items-center mb-4 md:mb-6 shrink-0">
                      <h3 className="font-heading text-2xl md:text-3xl text-stone-100 italic flex items-center gap-2"><Ghost className="w-5 h-5 md:w-6 md:h-6 text-rose-700"/> Lexical Anomalies</h3>
                      <button onClick={() => setShowHarvestModal(false)} className="text-stone-500 hover:text-rose-500 p-1"><X className="w-5 h-5 md:w-6 md:h-6"/></button>
                  </div>
                  <p className="text-stone-400 text-xs md:text-sm font-body italic mb-4">
                      The segmenter isolated {harvestedWords.length} elements from this text that do not exist in your current schema.
                  </p>
                  <textarea 
                      readOnly 
                      value={harvestedWords.join('\n')} 
                      className="w-full h-48 md:h-64 bg-black/50 border border-stone-800 rounded-sm p-3 md:p-4 text-stone-300 font-cn text-base outline-none custom-scrollbar resize-y mb-6"
                  />
                  <div className="flex justify-end gap-3 md:gap-4 shrink-0">
                      <button onClick={injectHarvestedWords} disabled={isProcessing || harvestedWords.length === 0} className="px-4 md:px-6 py-2 bg-rose-900/20 border border-rose-900/50 text-rose-500 font-body text-[10px] md:text-xs uppercase tracking-widest hover:bg-rose-900/40 hover:text-rose-400 rounded-sm w-full sm:w-auto flex items-center justify-center gap-2">
                          <BrainCircuit className="w-3 h-3 md:w-4 md:h-4" /> Send to PAIN
                      </button>
                      <button onClick={copyHarvestToClipboard} className="px-4 md:px-6 py-2 bg-rose-900/20 border border-rose-900/50 text-rose-500 font-body text-[10px] md:text-xs uppercase tracking-widest hover:bg-rose-900/40 hover:text-rose-400 rounded-sm w-full sm:w-auto flex items-center justify-center gap-2">
                          <Clipboard className="w-3 h-3 md:w-4 md:h-4" /> Copy to Clipboard
                      </button>
                  </div>
               </div>
            </div>
          )}

          {/* --- READER: LEXICON MANAGER MODAL --- */}
          {showLexiconModal && currentAppView === 'reader' && (
            <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/90 backdrop-blur-sm animate-in fade-in duration-300 p-2 md:p-4 lg:p-6">
                <div className="relative w-full max-w-5xl h-[90vh] md:h-[80vh] bg-zinc-950 border border-stone-800 shadow-2xl flex flex-col rounded-sm overflow-hidden">
                  <div className="p-4 md:p-8 flex flex-col h-full w-full">
                      <div className="flex justify-between items-center mb-4 md:mb-6 shrink-0">
                          <h3 className="font-heading text-2xl md:text-3xl text-stone-100 italic flex items-center gap-2 md:gap-3"><Library className="w-5 h-5 md:w-6 md:h-6 text-rose-700"/> Athenaeum Glossary</h3>
                          <button onClick={() => setShowLexiconModal(false)} className="text-stone-500 hover:text-rose-500 p-1"><X className="w-5 h-5 md:w-6 md:h-6"/></button>
                      </div>
                      
                      <div className="flex flex-col sm:flex-row justify-between items-start sm:items-center gap-4 mb-4 md:mb-6 border-b border-stone-800 pb-4 shrink-0 w-full">
                          <div className="flex flex-wrap gap-2 md:gap-4 w-full sm:w-auto">
                            <input type="file" ref={tsvInputRef} onChange={handleLexiconTSVUpload} className="hidden" accept=".txt,.tsv,.csv" />
                            <button onClick={() => tsvInputRef.current?.click()} className="px-3 md:px-4 py-2 bg-stone-900 border border-stone-700 text-stone-300 font-body text-[10px] md:text-xs uppercase tracking-widest hover:border-rose-500 hover:text-rose-400 transition-colors flex items-center gap-1 md:gap-2 flex-1 sm:flex-none justify-center">
                                {isProcessing ? <Zap className="w-3 h-3 md:w-4 md:h-4 animate-pulse text-rose-500"/> : <Upload className="w-3 h-3 md:w-4 md:h-4"/>} <span className="whitespace-nowrap">Upload Lexicon TSV</span>
                            </button>
                            <button onClick={() => exportToTSV(Object.values(userDict), 'Athenaeum_Glossary.tsv')} className="px-3 md:px-4 py-2 bg-stone-900 border border-stone-700 text-stone-300 font-body text-[10px] md:text-xs uppercase tracking-widest hover:border-rose-500 hover:text-rose-400 transition-colors flex items-center gap-1 md:gap-2 flex-1 sm:flex-none justify-center">
                                <Download className="w-3 h-3 md:w-4 md:h-4"/> <span className="whitespace-nowrap">Export Glossary</span>
                            </button>
                            {selectedGlossaryTerms.size > 0 && (
                                <button onClick={handleBulkInject} disabled={isProcessing} className="px-3 md:px-4 py-2 bg-rose-900/40 border border-rose-900 text-rose-300 font-body text-[10px] md:text-xs uppercase tracking-widest hover:bg-rose-800 hover:text-white transition-colors flex items-center gap-1 md:gap-2 shadow-[0_0_15px_rgba(225,29,72,0.2)] flex-1 sm:flex-none justify-center">
                                    <BrainCircuit className="w-3 h-3 md:w-4 md:h-4"/> <span className="whitespace-nowrap">Inject ({selectedGlossaryTerms.size})</span>
                                </button>
                            )}
                          </div>
                          <div className="flex items-center justify-between w-full sm:w-auto gap-4">
                              <button onClick={() => setSelectedGlossaryTerms(prev => prev.size === filteredLexiconEntries.length ? new Set() : new Set(filteredLexiconEntries.map(([term]) => term)))} className="text-[10px] text-stone-500 hover:text-stone-300 font-body uppercase tracking-widest transition-colors border border-stone-800 px-2 py-1 rounded-sm sm:border-none sm:p-0">
                                  {selectedGlossaryTerms.size === filteredLexiconEntries.length ? 'Deselect All' : 'Select Visible'}
                              </button>
                              <div className="text-[10px] md:text-xs font-body text-stone-500 uppercase tracking-widest whitespace-nowrap">{filteredLexiconEntries.length} / {Object.keys(userDict).length} Terms</div>
                          </div>
                      </div>
                      <div className="grid grid-cols-1 sm:grid-cols-2 gap-3 mb-4 shrink-0">
                          <input value={lexiconSearch} onChange={(e) => setLexiconSearch(e.target.value)} placeholder="Search Hanzi, pinyin, meaning..." className="bg-black/40 border border-stone-800 rounded-sm px-3 py-2 text-stone-300 outline-none text-sm" />
                          <select value={lexiconCategory} onChange={(e) => setLexiconCategory(e.target.value)} className="bg-black/40 border border-stone-800 rounded-sm px-3 py-2 text-stone-300 outline-none text-sm">
                              {lexiconCategories.map(cat => <option key={cat} value={cat}>{cat}</option>)}
                          </select>
                      </div>

                      <div className="flex-1 overflow-x-hidden overflow-y-auto custom-scrollbar border border-stone-900 bg-black/30 p-2 md:p-4 min-h-0 relative w-full">
                          {Object.keys(userDict).length === 0 ? (
                              <div className="absolute inset-0 flex flex-col items-center justify-center text-stone-600 font-body italic gap-3 p-4 text-center">
                                  <AlertCircle className="w-8 h-8 opacity-50" /><p>The Glossary is empty.</p>
                              </div>
                          ) : (
                              <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-3 gap-2 md:gap-4 w-full pb-4">
                                  {filteredLexiconEntries.map(([term, data]) => (
                                      <div key={term} onClick={() => setSelectedGlossaryTerms(prev => { const next = new Set(prev); if(next.has(term)) next.delete(term); else next.add(term); return next; })} className={`bg-stone-900/50 border ${selectedGlossaryTerms.has(term) ? 'border-rose-700 bg-rose-950/20' : 'border-stone-800'} p-3 md:p-4 rounded-sm group relative hover:border-rose-900/50 transition-colors cursor-pointer w-full overflow-hidden`}>
                                          <div className="absolute top-2 right-2 opacity-100 sm:opacity-0 group-hover:opacity-100 transition-all flex gap-1 bg-stone-900/90 rounded-sm p-1 sm:p-0">
                                              <button onClick={(e) => { e.stopPropagation(); injectIntoPAIN(term, data); }} className="text-stone-500 hover:text-emerald-400 transition-colors p-1" title="Inject into PAIN Engine"><BrainCircuit className="w-3 h-3 md:w-4 md:h-4" /></button>
                                              <button onClick={(e) => { e.stopPropagation(); deleteVocabTerm(term); }} className="text-stone-500 hover:text-rose-600 transition-colors p-1" title="Delete from Lexicon"><Trash2 className="w-3 h-3 md:w-4 md:h-4" /></button>
                                          </div>
                                          <div className="flex items-start justify-between mb-1 pr-12">
                                              <div className="font-cn text-xl md:text-2xl text-stone-200 truncate">{term}</div>
                                              <div className={`w-3 h-3 md:w-4 md:h-4 rounded-sm border shrink-0 ${selectedGlossaryTerms.has(term) ? 'bg-rose-600 border-rose-600' : 'border-stone-600'}`}></div>
                                          </div>
                                          <div className="text-rose-500 text-[10px] md:text-xs font-body mb-1 md:mb-2 truncate">{data.pinyin}</div>
                                          <div className="text-xs md:text-sm text-stone-400 font-body italic line-clamp-2 break-words">{data.meaning || data.def}</div>
                                          {data.category && <div className="mt-2 text-[8px] md:text-[9px] uppercase tracking-widest font-body text-stone-600 border border-stone-700 inline-block px-1 rounded-sm max-w-full truncate">{data.category}</div>}
                                      </div>
                                  ))}
                              </div>
                          )}
                      </div>
                  </div>
                </div>
            </div>
          )}

          {/* --- READER: DEEP DIVE MODAL --- */}
          {selection && activeManuscriptId && currentAppView === 'reader' && readerPanelOpen && (
            <div className="mandarin-contextual-sheet fixed right-0 bottom-0 z-50 flex items-stretch justify-end bg-black/40 pointer-events-auto no-print p-2">
              <div className="relative w-full bg-zinc-950 border border-stone-800 shadow-2xl p-1 rounded-sm overflow-y-auto custom-scrollbar">
                <div className="p-6 md:p-8 relative overflow-hidden">
                  <button aria-label="Close reader lookup" onClick={closeModal} className="absolute top-2 right-2 md:top-4 md:right-4 text-stone-600 hover:text-rose-600 p-2"><X className="w-5 h-5" /></button>
                  
                  <div style={{display:"none"}} className="flex flex-col sm:flex-row items-center gap-4 md:gap-6 mb-6 md:mb-8 text-center sm:text-left pt-4 sm:pt-0">
                    <div className="w-20 h-20 md:w-24 md:h-24 bg-black border border-stone-800 flex items-center justify-center shadow-inner shadow-rose-950/30 shrink-0 rounded-sm">
                      <span className={`font-cn text-stone-100 drop-shadow-[0_0_5px_rgba(255,255,255,0.2)] break-all px-2 ${selection.text.length > 2 ? 'text-xl' : selection.text.length > 1 ? 'text-3xl' : 'text-5xl md:text-6xl'}`}>
                          {script === 'TC' ? convertToSC(selection.text) : selection.text}
                      </span>
                    </div>
                    <div className="min-w-0 w-full">
                      <h3 className="font-heading text-2xl md:text-3xl text-rose-700 mb-1 border-b border-rose-900/30 pb-1 italic font-bold truncate">Analysis</h3>
                      <p className="font-body text-stone-500 italic text-xs md:text-sm mt-2">{selection.text.length > 1 ? "Compound Term / Phrase" : "Single Character"}</p>
                    </div>
                  </div>
                  
                  {(() => {
                      const analysisText = script === 'TC' ? convertToSC(selection.text) : selection.text;
                      const result = getLookupResult(analysisText);
                      const currentSegment = data.find(s => s.id === selection.segmentId);
                      const segmentIndex=data.findIndex(s=>s.id===selection.segmentId),adjacent=Object.fromEntries([['previous',data[segmentIndex-1]],['next',data[segmentIndex+1]]].filter(([,s])=>s?.sc).map(([k,s])=>[k,{text:s.sc,documentId:activeManuscriptId+':'+s.id}]));
                      const contextSentence = currentSegment?.sc;
                      const contextTranslation = currentSegment?.en;

                      return (
                        <div className="space-y-4">
                            <SharedLookupCard packId="modern-mandarin-reference" source={contextSentence||''} range={Number.isInteger(selection.start)?lookupRange(contextSentence||'',selection.start,selection.end):null} documentId={activeManuscriptId+':'+selection.segmentId} adjacent={adjacent} onRange={r=>setSelection({...selection,...r})} initialGrammar={!!selection.grammar} onClose={closeModal}/>
                            <details><summary>Personal lexicon / legacy deck bridge</summary><div className="border-b border-stone-800 pb-3">
                                <div className="flex items-center gap-2 text-[9px] md:text-[10px] uppercase tracking-widest text-stone-600 mb-1 font-body"><Search className="w-3 h-3 text-rose-800 shrink-0" /> <span className="truncate">Personal lexicon / legacy deck bridge</span></div>
                                <div className="font-body text-stone-300">
                                    <div className="text-lg md:text-xl text-rose-500 font-bold mb-1 flex items-center gap-2 md:gap-3 flex-wrap break-words">{result.pinyin}<button onClick={(e) => { e.stopPropagation(); handleSpeak(analysisText); }} className="text-stone-600 hover:text-rose-400 p-1"><Volume2 className="w-4 h-4" /></button></div>
                                    <div className="text-xs md:text-sm italic text-stone-400 break-words">{result.def || result.meaning}</div>
                                </div>
                            </div>
                            

                            {/* BRIDGE INJECTION BUTTON */}
                            <div className="pt-2">
                                 <button 
                                    onClick={() => {
                                        injectIntoPAIN(analysisText, result, contextSentence, contextTranslation);
                                    }}
                                    disabled={isProcessing}
                                    className="w-full flex items-center justify-center gap-2 py-3 bg-rose-950/40 hover:bg-rose-900 border border-rose-900 text-rose-300 hover:text-white rounded-sm transition-all font-body text-[10px] md:text-xs uppercase tracking-widest shadow-sm"
                                 >
                                     {isProcessing ? <Zap className="w-4 h-4 animate-pulse shrink-0" /> : <BrainCircuit className="w-4 h-4 shrink-0" />}
                                     <span className="truncate">{isProcessing ? "Injecting..." : "Inject into PAIN Engine"}</span>
                                 </button>
                                 <p className="text-[8px] md:text-[9px] font-body text-stone-600 text-center mt-2 px-2">Captures current sentence context for cloze drills.</p>
                            </div>
                            <div className="border-t border-stone-800 pt-4">
                                <div className="text-[9px] uppercase tracking-widest text-stone-600 mb-2">Segmentation Override</div>
                                <textarea value={segmentationDraft} onChange={e => setSegmentationDraft(e.target.value)} className="w-full h-20 bg-black/50 border border-stone-800 text-stone-300 p-2 rounded-sm text-sm resize-y" placeholder="Separate words with spaces" />
                                <button onClick={saveSegmentationDraft} className="mt-2 px-3 py-1 bg-stone-900 border border-stone-800 text-stone-300 text-[10px] uppercase tracking-widest rounded-sm">Save Segmentation</button>
                            </div>
                            <div className="border-t border-stone-800 pt-4">
                                <div className="text-[9px] uppercase tracking-widest text-stone-600 mb-2">Sentence Annotation</div>
                                <textarea value={annotationDraft} onChange={e => setAnnotationDraft(e.target.value)} className="w-full h-20 bg-black/50 border border-stone-800 text-stone-300 p-2 rounded-sm text-sm resize-y" placeholder="Grammar, context, memory hook..." />
                                <button onClick={saveAnnotationDraft} className="mt-2 px-3 py-1 bg-stone-900 border border-stone-800 text-stone-300 text-[10px] uppercase tracking-widest rounded-sm">Save Annotation</button>
                            </div></details>
                        </div>
                      );
                  })()}
                </div>
              </div>
            </div>
          )}

          {/* --- READER: INGESTION MODAL --- */}
          {showPasteModal && currentAppView === 'reader' && (
            <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/90 backdrop-blur-sm animate-in fade-in duration-300 p-2 md:p-4">
               <div className="relative w-full max-w-3xl bg-zinc-950 border border-stone-800 shadow-2xl p-4 md:p-8 flex flex-col max-h-[90vh] overflow-y-auto custom-scrollbar rounded-sm">
                  <div className="flex justify-between items-center mb-4 md:mb-6 shrink-0"><h3 className="font-heading text-2xl md:text-3xl text-stone-100 italic">Scribe's Input</h3><button onClick={() => setShowPasteModal(false)} className="text-stone-500 hover:text-rose-500 p-1"><X className="w-5 h-5 md:w-6 md:h-6"/></button></div>
                  <div className="flex flex-wrap gap-2 md:gap-4 mb-4 md:mb-6 border-b border-stone-800 pb-2 shrink-0">
                      <button onClick={() => setIngestTab('standard')} className={`flex items-center justify-center gap-1 md:gap-2 pb-2 text-[10px] md:text-xs font-body uppercase tracking-widest transition-colors flex-1 sm:flex-none ${ingestTab === 'standard' ? 'text-rose-500 border-b-2 border-rose-500' : 'text-stone-600 hover:text-stone-400'}`}><Clipboard className="w-3 h-3 md:w-4 md:h-4 shrink-0" /> <span className="truncate">Raw Text / TSV</span></button>
                      <button onClick={() => setIngestTab('align')} className={`flex items-center justify-center gap-1 md:gap-2 pb-2 text-[10px] md:text-xs font-body uppercase tracking-widest transition-colors flex-1 sm:flex-none ${ingestTab === 'align' ? 'text-rose-500 border-b-2 border-rose-500' : 'text-stone-600 hover:text-stone-400'}`}><Split className="w-3 h-3 md:w-4 md:h-4 shrink-0" /> <span className="truncate">Parallel Align</span></button>
                  </div>
                  {ingestTab === 'standard' && (
                      <div className="flex flex-col min-h-0 flex-grow">
                        <input type="text" value={importTitle} onChange={(e) => setImportTitle(e.target.value)} placeholder="Manuscript Title..." className="w-full bg-black/40 border border-stone-800 rounded-sm p-3 text-stone-200 font-heading text-lg md:text-xl focus:border-rose-900 outline-none mb-4 shrink-0"/>
                        <textarea value={pasteContent} onChange={(e) => setPasteContent(e.target.value)} placeholder="Paste pure Chinese text (or SC [TAB] TC [TAB] EN)..." className="w-full min-h-[200px] h-64 bg-black/40 border border-stone-800 rounded-sm p-3 md:p-4 text-stone-300 font-cn text-base md:text-lg outline-none mb-4 md:mb-6 custom-scrollbar resize-y"/>
                      </div>
                  )}
                  {ingestTab === 'align' && (
                      <div className="flex flex-col min-h-0 flex-grow">
                        <input type="text" value={importTitle} onChange={(e) => setImportTitle(e.target.value)} placeholder="Manuscript Title..." className="w-full bg-black/40 border border-stone-800 rounded-sm p-3 text-stone-200 font-heading text-lg md:text-xl focus:border-rose-900 outline-none mb-4 shrink-0"/>
                        <div className="grid grid-cols-1 sm:grid-cols-2 gap-4 mb-4 md:mb-6 flex-grow min-h-[200px]">
                            <textarea value={alignSource} onChange={(e) => setAlignSource(e.target.value)} placeholder="Source (Chinese)..." className="w-full h-full min-h-[150px] bg-black/40 border border-stone-800 rounded-sm p-3 md:p-4 text-stone-300 font-cn text-base md:text-lg outline-none custom-scrollbar resize-y"/>
                            <textarea value={alignTarget} onChange={(e) => setAlignTarget(e.target.value)} placeholder="Reference (English)..." className="w-full h-full min-h-[150px] bg-black/40 border border-stone-800 rounded-sm p-3 md:p-4 text-stone-400 font-body text-base md:text-lg outline-none custom-scrollbar resize-y"/>
                        </div>
                      </div>
                  )}
                  {manuscriptPreview && (
                      <div className="border border-rose-900/40 bg-rose-950/20 p-3 rounded-sm mb-4">
                          <div className="text-[10px] uppercase tracking-widest text-rose-500 mb-2">Preview before inscription</div>
                          <div className="grid grid-cols-3 gap-2 text-xs mb-2">
                              <div><span className="text-stone-600">Mode</span><div className="text-stone-300">{manuscriptPreview.mode}</div></div>
                              <div><span className="text-stone-600">Rows</span><div className="text-stone-300">{manuscriptPreview.rows}</div></div>
                              <div><span className="text-stone-600">Title</span><div className="text-stone-300 truncate">{manuscriptPreview.title}</div></div>
                          </div>
                          <div className="space-y-1">{manuscriptPreview.samples.map((sample, index) => <div key={index} className="text-xs text-stone-500 truncate">{sample}</div>)}</div>
                      </div>
                  )}
                  <div className="flex justify-end gap-3 md:gap-4 mt-2 md:mt-6 shrink-0">
                      <button onClick={() => { setManuscriptPreview(null); setShowPasteModal(false); }} className="px-4 md:px-6 py-2 border border-stone-800 text-stone-500 font-body text-[10px] md:text-xs uppercase tracking-widest hover:text-stone-300 rounded-sm">Discard</button>
                      <button onClick={handlePasteSubmit} className="px-4 md:px-6 py-2 bg-rose-900/20 border border-rose-900/50 text-rose-500 font-body text-[10px] md:text-xs uppercase tracking-widest hover:bg-rose-900/40 hover:text-rose-400 rounded-sm">{manuscriptPreview ? 'Confirm Import' : 'Preview'}</button>
                  </div>
               </div>
            </div>
          )}

          {/* --- READER: SENTENCE STUDY --- */}
          {showSentenceStudy && activeManuscript && (
            <div className="fixed inset-0 bg-black/85 backdrop-blur-sm z-50 flex items-center justify-center p-4">
                <div className="bg-zinc-950 border border-stone-800 rounded-sm shadow-2xl w-full max-w-2xl p-6">
                    <div className="flex justify-between items-center mb-4">
                        <h3 className="font-heading text-2xl text-stone-100 italic">Sentence Study</h3>
                        <button onClick={() => setShowSentenceStudy(false)} className="text-stone-500 hover:text-rose-500"><X className="w-5 h-5" /></button>
                    </div>
                    {activeManuscript.content?.length > 0 && (
                        <div className="text-center">
                            <div className="text-[10px] uppercase tracking-widest text-stone-600 mb-4">{sentenceIndex + 1} / {activeManuscript.content.length}</div>
                            <div className="font-cn text-3xl text-stone-100 leading-loose mb-6">{activeManuscript.content[sentenceIndex]?.sc}</div>
                            {sentenceFlipped && <div className="text-xl text-stone-400 italic mb-6">{activeManuscript.content[sentenceIndex]?.en || 'No translation available.'}</div>}
                            <div className="flex justify-center gap-3">
                                <button onClick={() => setSentenceFlipped(prev => !prev)} className="px-4 py-2 border border-rose-900 text-rose-400 rounded-sm text-[10px] uppercase tracking-widest">Reveal</button>
                                <button onClick={() => handleSpeak(activeManuscript.content[sentenceIndex]?.sc)} className="px-4 py-2 border border-stone-800 text-stone-400 rounded-sm text-[10px] uppercase tracking-widest">Speak</button>
                                <button onClick={() => { setSentenceIndex(prev => (prev + 1) % activeManuscript.content.length); setSentenceFlipped(false); }} className="px-4 py-2 bg-stone-900 border border-stone-800 text-stone-300 rounded-sm text-[10px] uppercase tracking-widest">Next</button>
                            </div>
                        </div>
                    )}
                </div>
            </div>
          )}

          {/* --- PAIN: RELATION GRAPH --- */}
          {showRelationGraph && (
            <div className="fixed inset-0 bg-black/85 backdrop-blur-sm z-50 flex items-center justify-center p-4">
                <div className="bg-zinc-950 border border-stone-800 rounded-sm shadow-2xl w-full max-w-3xl p-6 max-h-[90vh] overflow-y-auto custom-scrollbar">
                    <div className="flex justify-between items-center mb-4">
                        <h3 className="font-heading text-2xl text-stone-100 italic">Semantic Relation Graph</h3>
                        <button onClick={() => setShowRelationGraph(false)} className="text-stone-500 hover:text-rose-500"><X className="w-5 h-5" /></button>
                    </div>
                    <div className="text-sm text-stone-500 mb-4">Seed: <span className="font-cn text-stone-200">{activePainCard?.hanzi || cards[0]?.hanzi || 'No card'}</span></div>
                    <div className="grid grid-cols-1 md:grid-cols-2 gap-3">
                        {relationGraph.map(({ card, score }) => (
                            <div key={card.id} className="border border-stone-800 bg-black/40 p-3 rounded-sm">
                                <div className="flex justify-between"><span className="font-cn text-2xl text-stone-100">{card.hanzi}</span><span className="text-[10px] text-rose-500 uppercase tracking-widest">Score {score}</span></div>
                                <div className="text-xs text-stone-500">{card.category}</div>
                                <div className="text-sm text-stone-400 italic line-clamp-2">{card.meaning}</div>
                            </div>
                        ))}
                    </div>
                </div>
            </div>
          )}

          {/* --- PAIN: DATA AUDIT --- */}
          {showDataAudit && (
            <div className="fixed inset-0 bg-black/85 backdrop-blur-sm z-50 flex items-center justify-center p-4">
                <div className="bg-zinc-950 border border-stone-800 rounded-sm shadow-2xl w-full max-w-4xl p-6 max-h-[90vh] overflow-y-auto custom-scrollbar">
                    <div className="flex justify-between items-center mb-4">
                        <h3 className="font-heading text-2xl text-stone-100 italic">Data Quality Audit</h3>
                        <button onClick={() => setShowDataAudit(false)} className="text-stone-500 hover:text-rose-500"><X className="w-5 h-5" /></button>
                    </div>
                    <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
                        {[
                            ['Missing Pinyin', dataAudit.missingPinyin],
                            ['Missing Example', dataAudit.missingExample],
                            ['Missing Distractors', dataAudit.missingDistractors],
                            ['Missing Chinese Definition', dataAudit.missingDefinition],
                            ['Missing Tags', dataAudit.missingTags]
                        ].map(([label, list]) => (
                            <div key={label} className="border border-stone-800 bg-black/40 p-3 rounded-sm">
                                <div className="flex justify-between mb-2"><span className="text-[10px] uppercase tracking-widest text-stone-500">{label}</span><span className="text-rose-500">{list.length}</span></div>
                                <div className="flex flex-wrap gap-1">{list.slice(0, 12).map(card => <button key={card.id} onClick={() => setEditingCard({ ...card, tags: (card.tags || []).join(', ') })} className="px-2 py-1 border border-stone-800 rounded-sm font-cn text-stone-300">{card.hanzi}</button>)}</div>
                            </div>
                        ))}
                        <div className="md:col-span-2 border border-stone-800 bg-black/40 p-3 rounded-sm">
                            <div className="text-[10px] uppercase tracking-widest text-stone-500 mb-2">Duplicate Merge</div>
                            {dataAudit.duplicates.length === 0 ? <div className="text-stone-600 italic">No duplicate Hanzi entries found.</div> : dataAudit.duplicates.map(([term, group]) => (
                                <div key={term} className="flex items-center justify-between border-t border-stone-900 py-2">
                                    <span className="font-cn text-stone-200">{term} <span className="font-body text-stone-600">({group.length})</span></span>
                                    <button onClick={() => mergeDuplicateGroup(term)} className="px-3 py-1 border border-rose-900 text-rose-400 rounded-sm text-[10px] uppercase tracking-widest">Merge</button>
                                </div>
                            ))}
                        </div>
                    </div>
                </div>
            </div>
          )}

          {/* --- SYNC SETTINGS --- */}
          {showSyncSettings && (
            <div className="fixed inset-0 bg-black/85 backdrop-blur-sm z-50 flex items-center justify-center p-4">
                <div className="bg-zinc-950 border border-stone-800 rounded-sm shadow-2xl w-full max-w-2xl p-6 max-h-[90vh] overflow-y-auto custom-scrollbar">
                    <div className="flex justify-between items-center mb-4">
                        <h3 className="font-heading text-2xl text-stone-100 italic">Sync Settings</h3>
                        <button onClick={() => setShowSyncSettings(false)} className="text-stone-500 hover:text-rose-500"><X className="w-5 h-5" /></button>
                    </div>
                    <div className="space-y-3 text-sm">
                        <div className="border border-stone-800 bg-black/40 p-3 rounded-sm"><span className="text-stone-600">Mode:</span> <span className={user ? 'text-emerald-400' : 'text-amber-200'}>{user ? 'Cloud sync active' : 'Local archive mode'}</span></div>
                        <div className="border border-stone-800 bg-black/40 p-3 rounded-sm"><span className="text-stone-600">App ID:</span> <span className="text-stone-300">{appId}</span></div>
                        <div className="border border-stone-800 bg-black/40 p-3 rounded-sm"><span className="text-stone-600">Archive:</span> <span className="text-stone-300 break-all">{cloudArchiveId}</span></div>
                        <div className="border border-stone-800 bg-black/40 p-3 rounded-sm"><span className="text-stone-600">Signed-in UID:</span> <span className="text-stone-300 break-all">{user?.uid || 'Not signed in'}</span></div>
                        <div className="border border-stone-800 bg-black/40 p-3 rounded-sm"><span className="text-stone-600">Firebase Config:</span> <span className="text-stone-300">{Object.keys(firebaseConfig || {}).length ? 'Provided' : 'Not provided'}</span></div>
                        <div className="border border-stone-800 bg-black/40 p-3 rounded-sm space-y-2">
                            <div className="flex items-center justify-between gap-3">
                                <span className="text-stone-300 uppercase tracking-widest text-[10px]">Cloud Firebase Config</span>
                                <span className={user ? "text-emerald-400 text-[10px] uppercase tracking-widest" : "text-stone-600 text-[10px] uppercase tracking-widest"}>{user ? "Live" : "Not Connected"}</span>
                            </div>
                            <textarea value={cloudConfigDraft} onChange={e => setCloudConfigDraft(e.target.value)} spellCheck={false} className="w-full h-32 bg-black/60 border border-stone-800 text-stone-300 p-3 rounded-sm font-mono text-xs outline-none focus:border-rose-900 custom-scrollbar resize-y" placeholder='{"apiKey":"...","authDomain":"...","projectId":"...","storageBucket":"...","messagingSenderId":"...","appId":"..."}' />
                            <div className="flex flex-wrap gap-2">
                                <button onClick={handleSaveCloudConfig} className="px-3 py-2 border border-emerald-900 bg-emerald-950/20 text-emerald-400 rounded-sm text-[10px] uppercase tracking-widest">Save and Reload</button>
                                <button onClick={handleClearCloudConfig} className="px-3 py-2 border border-stone-800 bg-stone-900 text-stone-400 rounded-sm text-[10px] uppercase tracking-widest">Return to Local</button>
                                <button onClick={runCloudDiagnostic} disabled={isProcessing || !user} className="px-3 py-2 border border-emerald-900 bg-emerald-950/20 text-emerald-400 rounded-sm text-[10px] uppercase tracking-widest disabled:opacity-40">Test Cloud Write</button>
                                <button onClick={pushLocalDataToCloud} disabled={isProcessing} className="px-3 py-2 border border-blue-900 bg-blue-950/30 text-blue-400 rounded-sm text-[10px] uppercase tracking-widest disabled:opacity-40">Push Local Archive</button>
                            </div>
                            {syncStatus && <p className="text-stone-400 text-xs">{syncStatus}</p>}
                        </div>
                        <p className="text-stone-500 italic">Local mode stores data in this browser. With Firebase active, manuscripts, reader annotations, segmentation edits, cards, dictionary entries, and activity sync live through Firestore.</p>
                    </div>
                </div>
            </div>
          )}

          {/* --- PAIN: CARD BROWSER --- */}
          {showCardBrowser && currentAppView === 'pain' && (
            <div className="fixed inset-0 bg-black/85 backdrop-blur-sm z-50 flex items-center justify-center p-2 md:p-4">
                <div className="bg-zinc-950 rounded-sm w-full max-w-5xl p-4 md:p-6 shadow-2xl border border-stone-800 max-h-[90vh] overflow-hidden flex flex-col">
                    <div className="flex justify-between items-center mb-4 shrink-0">
                        <h3 className="text-xl md:text-2xl font-bold text-stone-200 font-heading tracking-widest italic">PAIN Card Browser</h3>
                        <button onClick={() => setShowCardBrowser(false)} className="text-stone-500 hover:text-stone-300 p-1"><X className="w-5 h-5" /></button>
                    </div>
                    <div className="grid grid-cols-1 sm:grid-cols-2 gap-3 mb-4">
                        <input value={cardSearch} onChange={e => setCardSearch(e.target.value)} placeholder="Search cards, tags, pinyin..." className="bg-black/50 border border-stone-800 text-stone-200 px-3 py-2 rounded-sm outline-none" />
                        <select value={cardFilter} onChange={e => setCardFilter(e.target.value)} className="bg-black/50 border border-stone-800 text-stone-200 px-3 py-2 rounded-sm outline-none">
                            <option value="due">Due today</option>
                            <option value="all">All cards</option>
                            <option value="weak">Weak</option>
                            <option value="new">New</option>
                            <option value="mastered">Mastered</option>
                            <option value="missing">Missing data</option>
                        </select>
                    </div>
                    <div className="flex flex-wrap items-center gap-2 mb-4 text-[10px] uppercase tracking-widest">
                        <button onClick={() => setSelectedCardIds(prev => prev.size === browserCards.length ? new Set() : new Set(browserCards.map(card => card.id)))} className="px-3 py-2 border border-stone-800 bg-stone-900 text-stone-300 rounded-sm">
                            {selectedCardIds.size === browserCards.length && browserCards.length > 0 ? 'Deselect visible' : 'Select visible'}
                        </button>
                        <button onClick={() => updateKnownStatus(Array.from(selectedCardIds), true)} disabled={selectedCardIds.size === 0} className="px-3 py-2 border border-blue-900 bg-blue-950/30 text-blue-400 rounded-sm disabled:opacity-40">Mark selected known</button>
                        <button onClick={() => updateKnownStatus(browserCards.map(card => card.id), true)} disabled={browserCards.length === 0} className="px-3 py-2 border border-emerald-900 bg-emerald-950/20 text-emerald-400 rounded-sm disabled:opacity-40">Mark filtered known</button>
                        <button onClick={() => updateKnownStatus(Array.from(selectedCardIds), false)} disabled={selectedCardIds.size === 0} className="px-3 py-2 border border-rose-900 bg-rose-950/20 text-rose-400 rounded-sm disabled:opacity-40">Reactivate selected</button>
                        <span className="text-stone-600 ml-auto">{selectedCardIds.size} selected</span>
                    </div>
                    <div className="overflow-y-auto custom-scrollbar border border-stone-900 bg-black/30 p-2 flex-1">
                        {browserCards.length === 0 ? (
                            <div className="text-stone-600 italic text-center py-10">No cards match this view.</div>
                        ) : (
                            <div className="grid grid-cols-1 md:grid-cols-2 gap-2">
                                {browserCards.map(card => (
                                    <div key={card.id} className="border border-stone-800 bg-stone-900/40 p-3 rounded-sm">
                                        <div className="flex justify-between gap-3">
                                            <div className="flex gap-2 min-w-0">
                                                <input type="checkbox" checked={selectedCardIds.has(card.id)} onChange={e => setSelectedCardIds(prev => { const next = new Set(prev); if (e.target.checked) next.add(card.id); else next.delete(card.id); return next; })} className="mt-1 shrink-0" />
                                                <div className="min-w-0">
                                                    <div className="font-cn text-2xl text-stone-100 truncate">{card.hanzi}</div>
                                                    <div className="text-rose-500 text-xs truncate">{card.pinyin}</div>
                                                </div>
                                            </div>
                                            <div className="flex gap-1 shrink-0">
                                                <button onClick={() => updateKnownStatus(card.id, !card.isMastered)} className={card.isMastered ? "text-emerald-400 hover:text-rose-400 p-1" : "text-stone-500 hover:text-blue-400 p-1"} title={card.isMastered ? "Reactivate for review" : "Mark known"}><Trophy className="w-4 h-4" /></button>
                                                <button onClick={() => setEditingCard({ ...card, tags: (card.tags || []).join(', ') })} className="text-stone-500 hover:text-emerald-400 p-1"><Feather className="w-4 h-4" /></button>
                                            </div>
                                        </div>
                                        <p className="text-sm text-stone-400 italic line-clamp-2 mt-1">{card.meaning}</p>
                                        <div className="flex flex-wrap gap-1 mt-2 text-[9px] uppercase tracking-widest">
                                            <span className="border border-stone-700 text-stone-500 px-1 rounded-sm">Due {card.dueDate || todayKey()}</span>
                                            <span className="border border-stone-700 text-stone-500 px-1 rounded-sm">Ease {(card.ease || 2.5).toFixed(2)}</span>
                                            {card.isMastered && <span className="border border-blue-900 text-blue-400 px-1 rounded-sm">Known</span>}
                                            {(card.tags || []).map(tag => <span key={tag} className="border border-rose-900/50 text-rose-400 px-1 rounded-sm">{tag}</span>)}
                                        </div>
                                    </div>
                                ))}
                            </div>
                        )}
                    </div>
                </div>
            </div>
          )}

          {/* --- PAIN: EDIT CARD MODAL --- */}
          {editingCard && (
            <div className="fixed inset-0 bg-black/85 backdrop-blur-sm z-50 flex items-center justify-center p-2 md:p-4">
                <div className="bg-zinc-950 rounded-sm w-full max-w-2xl p-4 md:p-6 shadow-2xl border border-stone-800 max-h-[90vh] overflow-y-auto custom-scrollbar">
                    <div className="flex justify-between items-center mb-4">
                        <h3 className="text-xl md:text-2xl font-bold text-stone-200 font-heading tracking-widest italic">Edit Synapse</h3>
                        <button onClick={() => setEditingCard(null)} className="text-stone-500 hover:text-stone-300 p-1"><X className="w-5 h-5" /></button>
                    </div>
                    <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                        {[
                            ['hanzi', 'Hanzi'], ['pinyin', 'Pinyin'], ['meaning', 'Meaning'], ['category', 'Category'],
                            ['tags', 'Tags'], ['register', 'Register'], ['clozeTarget', 'Cloze Target'], ['example', 'Example'], ['example_meaning', 'Translation'],
                            ['distractors', 'Distractors'], ['nuance_tip', 'Nuance Tip'], ['definition_cn', 'Monolingual Def'], ['notes', 'Notes']
                        ].map(([key, label]) => (
                            <label key={key} className={['example','example_meaning','distractors','nuance_tip','definition_cn','notes'].includes(key) ? 'sm:col-span-2' : ''}>
                                <span className="block text-[9px] uppercase tracking-widest text-stone-500 mb-1">{label}</span>
                                <textarea value={editingCard[key] || ''} onChange={e => setEditingCard(prev => ({ ...prev, [key]: e.target.value }))} className="w-full min-h-[42px] bg-black/50 border border-stone-800 text-stone-200 px-3 py-2 rounded-sm outline-none resize-y" />
                            </label>
                        ))}
                        <label>
                            <span className="block text-[9px] uppercase tracking-widest text-stone-500 mb-1">Due Date</span>
                            <input type="date" value={editingCard.dueDate || todayKey()} onChange={e => setEditingCard(prev => ({ ...prev, dueDate: e.target.value }))} className="w-full bg-black/50 border border-stone-800 text-stone-200 px-3 py-2 rounded-sm outline-none" />
                        </label>
                        <label>
                            <span className="block text-[9px] uppercase tracking-widest text-stone-500 mb-1">Ease</span>
                            <input type="number" step="0.05" min="1.3" max="3.5" value={editingCard.ease || 2.5} onChange={e => setEditingCard(prev => ({ ...prev, ease: Number(e.target.value) }))} className="w-full bg-black/50 border border-stone-800 text-stone-200 px-3 py-2 rounded-sm outline-none" />
                        </label>
                        {[
                            ['mastery_recognition', 'Recognition'],
                            ['mastery_production', 'Production'],
                            ['mastery_cloze', 'Cloze'],
                            ['mastery_nuance', 'Nuance'],
                            ['mastery_mono', 'Monolingual']
                        ].map(([key, label]) => (
                            <label key={key}>
                                <span className="block text-[9px] uppercase tracking-widest text-stone-500 mb-1">{label} Mastery</span>
                                <input type="number" min="0" max="100" value={editingCard[key] || 0} onChange={e => setEditingCard(prev => ({ ...prev, [key]: Number(e.target.value) }))} className="w-full bg-black/50 border border-stone-800 text-stone-200 px-3 py-2 rounded-sm outline-none" />
                            </label>
                        ))}
                    </div>
                    <div className="flex justify-end gap-3 mt-5">
                        <button onClick={() => setEditingCard(null)} className="px-4 py-2 border border-stone-800 text-stone-500 text-[10px] uppercase tracking-widest rounded-sm">Cancel</button>
                        <button onClick={saveEditedCard} className="px-4 py-2 bg-rose-900/40 border border-rose-900 text-rose-300 text-[10px] uppercase tracking-widest rounded-sm">Save Card</button>
                    </div>
                </div>
            </div>
          )}

          {/* --- PAIN: ADD CARD MODAL --- */}
          {showAddCardModal && currentAppView === 'pain' && (
            <div className="fixed inset-0 bg-black/80 backdrop-blur-sm z-50 flex items-center justify-center p-2 md:p-4">
                <div className="bg-zinc-950 rounded-sm w-full max-w-md p-4 md:p-6 shadow-2xl animate-in fade-in zoom-in duration-200 max-h-[90vh] overflow-y-auto custom-scrollbar border border-stone-800">
                    <div className="flex justify-between items-center mb-4 md:mb-6"><h3 className="text-xl md:text-2xl font-bold text-stone-200 font-heading tracking-widest italic">New Synapse</h3><button onClick={() => setShowAddCardModal(false)} className="text-stone-500 hover:text-stone-300 p-1"><X className="w-5 h-5" /></button></div>
                    <form onSubmit={handleAddCard} className="space-y-3 md:space-y-4">
                        <div className="grid grid-cols-1 sm:grid-cols-2 gap-3 md:gap-4">
                            <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Hanzi</label><input required placeholder="Hanzi" value={newCard.hanzi} onChange={e => setNewCard({...newCard, hanzi: e.target.value})} className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-cn px-2 py-1.5 md:py-1 outline-none" /></div>
                             <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Category</label><input placeholder="Category" value={newCard.category} onChange={e => setNewCard({...newCard, category: e.target.value})} className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-body px-2 py-1.5 md:py-1 outline-none" /></div>
                        </div>
                        <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Pinyin</label><input required placeholder="Pinyin" value={newCard.pinyin} onChange={e => setNewCard({...newCard, pinyin: e.target.value})} className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-body px-2 py-1.5 md:py-1 outline-none" /></div>
                        <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Meaning</label><input required placeholder="Meaning" value={newCard.meaning} onChange={e => setNewCard({...newCard, meaning: e.target.value})} className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-body px-2 py-1.5 md:py-1 outline-none" /></div>
                        <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Tags</label><input value={newCard.tags} onChange={e => setNewCard({...newCard, tags: e.target.value})} placeholder="HSK, literary, weak" className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-body px-2 py-1.5 md:py-1 outline-none" /></div>
                        <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Example Sentence</label><input placeholder="Example sentence" value={newCard.example} onChange={e => setNewCard({...newCard, example: e.target.value})} className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-cn px-2 py-1.5 md:py-1 outline-none" /></div>
                        <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Translation</label><input placeholder="Translation" value={newCard.example_meaning} onChange={e => setNewCard({...newCard, example_meaning: e.target.value})} className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-body px-2 py-1.5 md:py-1 outline-none" /></div>
                        <div><label className="block text-[9px] md:text-[10px] font-body text-stone-500 uppercase mb-1">Notes</label><input placeholder="Notes" value={newCard.notes} onChange={e => setNewCard({...newCard, notes: e.target.value})} className="w-full rounded-sm bg-black/50 border border-stone-800 text-stone-200 focus:border-rose-900 font-body px-2 py-1.5 md:py-1 outline-none" /></div>
                        <button type="submit" className="w-full bg-rose-900/40 text-rose-300 border border-rose-900 py-2.5 md:py-2 rounded-sm font-body text-[10px] md:text-xs uppercase tracking-widest hover:bg-rose-800 hover:text-white transition-colors flex items-center justify-center gap-2 mt-2 md:mt-4"><Save className="w-4 h-4" /> Inject</button>
                    </form>
                </div>
            </div>
          )}

          {/* --- PAIN: IMPORT JSON/TSV MODAL (WITH BASE KNOWLEDGE ASSIMILATION) --- */}
          {showPainImportModal && currentAppView === 'pain' && (
            <div className="fixed inset-0 bg-black/80 backdrop-blur-sm z-50 flex items-center justify-center p-2 md:p-4">
                <div className="bg-zinc-950 rounded-sm w-full max-w-lg p-4 md:p-8 shadow-2xl animate-in fade-in zoom-in duration-200 border border-stone-800 max-h-[90vh] overflow-y-auto custom-scrollbar">
                     <div className="flex justify-between items-center mb-4 md:mb-6"><h3 className="text-xl md:text-2xl font-bold text-stone-200 font-heading tracking-widest italic">Bulk Import PAIN Set</h3><button onClick={closePainImportModal} className="text-stone-500 hover:text-stone-300 p-1 disabled:opacity-40" disabled={isProcessing} title={isProcessing ? 'Import is running' : 'Close'}><X className="w-5 h-5" /></button></div>
                     <div className="flex justify-end mb-4 md:mb-6">
                        <button onClick={handleClearDatabase} className="flex items-center gap-1 md:gap-2 bg-red-950/30 text-red-400 px-2 md:px-3 py-1.5 rounded-sm hover:bg-red-900 hover:text-red-100 transition-colors text-[10px] md:text-xs border border-red-900/50 font-body uppercase tracking-wide"><AlertTriangle className="w-3 h-3" />Purge Queue</button>
                     </div>
                    <div className="mb-4 md:mb-6 flex flex-col gap-2">
                         <p className="text-[9px] md:text-[10px] text-stone-400 font-body uppercase tracking-widest">Option A: Upload TSV/CSV/JSON</p>
                         <div className="flex gap-2">
                             <input type="file" accept=".csv,.json,.tsv,.txt" ref={painFileInputRef} onChange={(e) => { const f = e.target.files[0]; if(!f)return; const r = new FileReader(); r.onload = ev => setPainImportInput(ev.target.result); r.readAsText(f); e.target.value = null; }} className="hidden" />
                             <button onClick={() => painFileInputRef.current?.click()} className="flex items-center gap-2 bg-stone-900 text-stone-300 px-3 md:px-4 py-2 rounded-sm hover:bg-stone-800 transition-colors text-[9px] md:text-[10px] uppercase tracking-widest border border-stone-800 font-body w-full sm:w-auto justify-center"><Upload className="w-3 h-3 md:w-4 md:h-4" />Select File</button>
                         </div>
                    </div>
                    <p className="text-[9px] md:text-[10px] text-stone-400 mb-1 md:mb-2 font-body uppercase tracking-widest">Option B: Paste Raw Data</p>
                    <textarea value={painImportInput} onChange={e => setPainImportInput(e.target.value)} className="w-full h-24 md:h-32 rounded-sm bg-black/50 border border-stone-800 font-body text-[10px] md:text-xs text-stone-400 focus:border-rose-900 mb-2 p-2 md:p-3 outline-none custom-scrollbar resize-y" placeholder="Hanzi | Pinyin | Meaning | Cat | Notes | Ex | ExTrans" />
                    {painImportAnalysis && (
                        <div className="mb-3 border border-stone-800 bg-black/40 rounded-sm p-3">
                            <div className="flex flex-wrap gap-3 text-[10px] uppercase tracking-widest font-body mb-2">
                                <span className="text-stone-400">Rows: {painImportAnalysis.total}</span>
                                <span className="text-emerald-500">Valid: {painImportAnalysis.valid.length}</span>
                                <span className={painImportAnalysis.issues.length ? 'text-red-400' : 'text-stone-600'}>Issues: {painImportAnalysis.issues.length}</span>
                            </div>
                            {painImportAnalysis.valid.slice(0, 3).length > 0 && (
                                <div className="grid grid-cols-1 gap-1 mb-2">
                                    {painImportAnalysis.valid.slice(0, 3).map(item => <div key={item.id || item.hanzi} className="text-xs text-stone-400 truncate"><span className="font-cn text-stone-200">{item.hanzi}</span> - {item.meaning}</div>)}
                                </div>
                            )}
                            {painImportAnalysis.issues.slice(0, 3).map(issue => (
                                <div key={`${issue.index}-${issue.term}`} className="text-[10px] text-red-400 font-body">Row {issue.index}: {issue.term} - {issue.issues.join(', ')}</div>
                            ))}
                        </div>
                    )}
                    {painImportError && <p className="text-red-500 text-xs md:text-sm mb-3 font-body italic">{painImportError}</p>}
                    {importProgress?.scope === 'pain-import' && (
                        <div className="mb-3 border border-rose-900/50 bg-black/60 rounded-sm p-3 shadow-inner">
                            <div className="flex items-center justify-between gap-3 mb-2">
                                <div className="flex items-center gap-2 min-w-0">
                                    <Zap className="w-4 h-4 text-rose-500 animate-pulse shrink-0" />
                                    <span className="text-[10px] md:text-xs text-stone-200 uppercase tracking-widest truncate">{importProgress.label}</span>
                                </div>
                                <span className="text-[10px] md:text-xs text-stone-400 whitespace-nowrap">
                                    {importProgress.total ? `${importProgress.current} / ${importProgress.total}` : 'Working'}
                                </span>
                            </div>
                            {importProgress.total > 0 && (
                                <div className="h-2 bg-stone-900 border border-stone-800 rounded-sm overflow-hidden">
                                    <div
                                        className="h-full bg-rose-700 transition-all"
                                        style={{ width: `${Math.max(4, Math.min(100, Math.round((importProgress.current / importProgress.total) * 100)))}%` }}
                                    />
                                </div>
                            )}
                            {syncStatus && <p className="text-[10px] text-stone-500 mt-2 break-words">{syncStatus}</p>}
                        </div>
                    )}
                    <div className="flex justify-end mt-2 md:mt-4 mb-6 md:mb-8 border-b border-stone-800 pb-6 md:pb-8">
                        <button onClick={handlePainImportData} disabled={isProcessing || !painImportAnalysis?.valid?.length} className="bg-rose-900/40 text-rose-300 border border-rose-900 px-4 md:px-6 py-2 rounded-sm text-[10px] md:text-xs font-body uppercase tracking-widest hover:bg-rose-800 hover:text-white transition-colors w-full sm:w-auto disabled:opacity-40">{isProcessing ? 'Ingesting...' : `Ingest ${painImportAnalysis?.valid?.length || 0} Valid Rows`}</button>
                    </div>

                    <div className="flex flex-col gap-2">
                         <p className="text-[9px] md:text-[10px] text-emerald-600/80 font-body uppercase tracking-widest font-bold">Option C: Assimilate Base Lexicon (HSK 1-6)</p>
                         <p className="text-[10px] text-stone-500 font-body italic mb-1 md:mb-2">Uploads 11-column PAIN TSV directly into both the Reader Glossary and the PAIN Engine queue. Automatically chunks large datasets.</p>
                         <div className="flex gap-2">
                             <input type="file" accept=".csv,.json,.tsv,.txt" ref={baseKnowledgeInputRef} onChange={handleBaseKnowledgeUpload} className="hidden" />
                             <button onClick={() => baseKnowledgeInputRef.current?.click()} disabled={isProcessing} className="flex items-center gap-2 bg-emerald-950/20 text-emerald-500 px-3 md:px-4 py-2 rounded-sm hover:bg-emerald-900/40 hover:text-emerald-400 transition-colors text-[9px] md:text-[10px] uppercase tracking-widest border border-emerald-900/30 font-body w-full justify-center">
                                 {isProcessing ? <Zap className="w-3 h-3 md:w-4 md:h-4 animate-pulse" /> : <Database className="w-3 h-3 md:w-4 md:h-4" />} 
                                 <span className="truncate">{isProcessing ? 'Assimilating Base Data...' : 'Upload Massive HSK Schema'}</span>
                             </button>
                         </div>
                    </div>
                </div>
            </div>
          )}

      </div>
    </div>
  );
};

export default App;
