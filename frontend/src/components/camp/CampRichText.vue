<template>
  <div class="camp-rich">
    <!-- Same toolbar and editor styles as the program description of an activity. -->
    <div class="rich-editor-toolbar rich-editor-toolbar--compact">
      <button type="button" :class="{ 'toolbar-btn--active': state.bold }" title="Fett" @mousedown.prevent @click="exec('bold')"><b>B</b></button>
      <button type="button" :class="{ 'toolbar-btn--active': state.italic }" title="Kursiv" @mousedown.prevent @click="exec('italic')"><i>I</i></button>
      <button type="button" :class="{ 'toolbar-btn--active': state.underline }" title="Unterstrichen" @mousedown.prevent @click="exec('underline')"><u>U</u></button>
      <span class="toolbar-sep"></span>
      <button type="button" :class="{ 'toolbar-btn--active': block === 'h3' }" title="Zwischentitel" @mousedown.prevent @click="toggleBlock('h3')"><Heading :size="13" aria-hidden="true" /> Titel</button>
      <button type="button" :class="{ 'toolbar-btn--active': block === 'blockquote' }" title="Zitat" @mousedown.prevent @click="toggleBlock('blockquote')"><Quote :size="13" aria-hidden="true" /> Zitat</button>
      <span class="toolbar-sep"></span>
      <button type="button" :class="{ 'toolbar-btn--active': state.ul }" title="Aufzählung" @mousedown.prevent @click="exec('insertUnorderedList')">• Liste</button>
      <button type="button" :class="{ 'toolbar-btn--active': state.ol }" title="Nummerierte Liste" @mousedown.prevent @click="exec('insertOrderedList')">1. Liste</button>
      <span class="toolbar-sep"></span>
      <button type="button" title="Link einfügen" @mousedown.prevent="saveSelection" @click="openLink">🔗 Link</button>
      <button type="button" title="Formatierung entfernen" @mousedown.prevent @click="clearFormat"><X :size="12" aria-hidden="true" /> Format</button>
    </div>
    <div v-if="linkOpen" class="camp-rich-link">
      <input
        ref="linkInput"
        v-model="linkUrl"
        type="url"
        placeholder="https://…"
        aria-label="Link-Adresse"
        @keydown.enter.prevent="applyLink"
        @keydown.esc.prevent="linkOpen = false"
      />
      <button type="button" class="btn-primary btn-sm" @click="applyLink">Einfügen</button>
      <button type="button" class="btn-cancel btn-sm" @click="linkOpen = false">Abbrechen</button>
    </div>
    <div
      ref="editor"
      class="rich-editor rich-editor--compact camp-rich-editor"
      contenteditable="true"
      role="textbox"
      aria-multiline="true"
      :aria-label="label"
      :data-placeholder="placeholder"
      @input="emitValue"
      @paste="onPaste"
      @focus="onFocus"
      @mouseup="updateState"
      @keyup="updateState"
    ></div>
  </div>
</template>

<script setup lang="ts">
import { nextTick, onMounted, ref } from 'vue'
import { Heading, Quote, X } from 'lucide-vue-next'
import { defaultRichTextToolbarState, readRichTextToolbarState } from '../../utils/richTextToolbar'
import { sanitizePostHtml } from '../../utils/campPostText'

/** Rich text field for the Lagerdraht (bold, italic, headings, quotes, lists, links). */
const props = defineProps<{ modelValue: string; label: string; placeholder?: string }>()
const emit = defineEmits<{ 'update:modelValue': [value: string] }>()

const editor = ref<HTMLDivElement | null>(null)
const state = ref(defaultRichTextToolbarState())
const block = ref('')
const linkOpen = ref(false)
const linkUrl = ref('https://')
const linkInput = ref<HTMLInputElement | null>(null)
let savedRange: Range | null = null

onMounted(() => {
  if (editor.value) editor.value.innerHTML = sanitizePostHtml(props.modelValue)
})

function emitValue() {
  if (editor.value) emit('update:modelValue', sanitizePostHtml(editor.value.innerHTML))
}
function onFocus() {
  document.execCommand('defaultParagraphSeparator', false, 'p')
  updateState()
}
function updateState() {
  const sel = window.getSelection()
  const node = sel?.anchorNode
  const el = node && (node.nodeType === 1 ? (node as HTMLElement) : node.parentElement)
  if (!el || !editor.value?.contains(el)) return
  state.value = readRichTextToolbarState(el)
  block.value = String(document.queryCommandValue('formatBlock') || '').toLowerCase()
}
function exec(cmd: string, value?: string) {
  editor.value?.focus()
  document.execCommand(cmd, false, value)
  emitValue()
  updateState()
}
function toggleBlock(tag: 'h3' | 'blockquote') {
  exec('formatBlock', block.value === tag ? 'p' : tag)
}
function clearFormat() {
  exec('removeFormat')
  exec('formatBlock', 'p')
}

function saveSelection() {
  const sel = window.getSelection()
  savedRange = sel && sel.rangeCount && editor.value?.contains(sel.anchorNode) ? sel.getRangeAt(0).cloneRange() : null
}
async function openLink() {
  linkUrl.value = 'https://'
  linkOpen.value = true
  await nextTick()
  linkInput.value?.focus()
}
function applyLink() {
  const url = linkUrl.value.trim()
  linkOpen.value = false
  if (!/^(https?:|mailto:)/i.test(url)) return
  editor.value?.focus()
  if (savedRange) {
    const sel = window.getSelection()
    sel?.removeAllRanges()
    sel?.addRange(savedRange)
  }
  if (savedRange && !savedRange.collapsed) exec('createLink', url)
  else exec('insertHTML', `<a href="${url.replace(/"/g, '%22')}">${url.replace(/</g, '&lt;')}</a>`)
}

// Pasted content keeps only the formatting the Lagerdraht supports.
function onPaste(e: ClipboardEvent) {
  const data = e.clipboardData
  if (!data) return
  e.preventDefault()
  const html = data.getData('text/html')
  if (html) {
    document.execCommand('insertHTML', false, sanitizePostHtml(html))
  } else {
    document.execCommand('insertText', false, data.getData('text/plain'))
  }
  emitValue()
}
</script>

<style scoped>
.camp-rich {
  display: flex;
  flex-direction: column;
}
.camp-rich :deep(.rich-editor-toolbar) {
  border-radius: 8px 8px 0 0;
}
.camp-rich-editor {
  min-height: 110px;
  border-top-left-radius: 0;
  border-top-right-radius: 0;
}
.camp-rich-editor :deep(h3) {
  margin: 10px 0 4px;
  font-size: 1rem;
  font-weight: 800;
  text-transform: uppercase;
}
.camp-rich-editor :deep(blockquote) {
  margin: 6px 0;
  padding: 4px 12px;
  border-left: 3px solid var(--accent);
  color: var(--text-secondary);
  font-style: italic;
}
.camp-rich-link {
  display: flex;
  gap: 6px;
  align-items: center;
  padding: 6px;
  border: 1px solid var(--border);
  border-top: none;
  background: var(--bg-elevated);
}
.camp-rich-link input {
  flex: 1;
  min-width: 0;
  padding: 5px 8px;
  border: 1px solid var(--border-strong);
  border-radius: 6px;
}
</style>
