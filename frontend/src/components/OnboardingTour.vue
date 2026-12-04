<template>
  <!-- Welcome card: shown when the tour is pending; does not cover the page. -->
  <Teleport to="body">
    <div v-if="promptVisible" class="onboarding-welcome-backdrop" @click.self="postponePrompt">
      <section
        class="onboarding-welcome"
        role="dialog"
        aria-modal="true"
        aria-labelledby="onboarding-welcome-title"
        aria-describedby="onboarding-welcome-text"
        tabindex="-1"
        @keydown.esc="postponePrompt"
      >
        <button type="button" class="onboarding-card__close" aria-label="Später" title="Später" @click="postponePrompt">
          <X :size="18" aria-hidden="true" />
        </button>
        <div class="onboarding-welcome__icon" aria-hidden="true"><Compass :size="30" /></div>
        <h2 id="onboarding-welcome-title" class="onboarding-welcome__title">Willkommen bei DPWeb!</h2>
        <p id="onboarding-welcome-text" class="onboarding-welcome__text">
          Möchtest du eine kurze Tour durch DPWeb? Sie dauert nur ein paar Minuten. Du kannst sie
          jederzeit beenden und später über das Fragezeichen oben neu starten.
        </p>
        <ErrorAlert :error="promptError" />
        <div class="onboarding-welcome__actions">
          <button ref="welcomeStartRef" type="button" class="btn-primary onboarding-welcome__start" :disabled="promptBusy" @click="startTour(null)">Tour starten</button>
          <div class="onboarding-welcome__secondary">
            <button type="button" class="btn-secondary" :disabled="promptBusy" @click="postponePrompt">Später</button>
            <button type="button" class="btn-cancel" :disabled="promptBusy" @click="handleDismiss">Nicht mehr anzeigen</button>
          </div>
        </div>
      </section>
    </div>

    <!-- Running tour: darkens everything except the explained element. -->
    <div v-if="tourActive && currentStep" class="onboarding-layer">
      <template v-if="rect">
        <div class="onboarding-shade" :style="{ top: '0px', left: '0px', right: '0px', height: rect.top + 'px' }" />
        <div class="onboarding-shade" :style="{ top: rect.top + rect.height + 'px', left: '0px', right: '0px', bottom: '0px' }" />
        <div class="onboarding-shade" :style="{ top: rect.top + 'px', left: '0px', width: rect.left + 'px', height: rect.height + 'px' }" />
        <div class="onboarding-shade" :style="{ top: rect.top + 'px', left: rect.left + rect.width + 'px', right: '0px', height: rect.height + 'px' }" />
        <div class="onboarding-ring" :style="{ top: rect.top + 'px', left: rect.left + 'px', width: rect.width + 'px', height: rect.height + 'px' }" />
        <!-- Only click steps let the user interact with the highlighted element. -->
        <div v-if="!waitingForClick" class="onboarding-blocker" :style="{ top: rect.top + 'px', left: rect.left + 'px', width: rect.width + 'px', height: rect.height + 'px' }" />
      </template>
      <div v-else class="onboarding-shade" :style="{ inset: '0px' }" />

      <section
        v-show="!searching"
        ref="cardRef"
        class="onboarding-card"
        :class="{ 'onboarding-card--centered': !rect }"
        :style="cardStyle"
        role="dialog"
        aria-modal="true"
        aria-labelledby="onboarding-step-title"
        aria-describedby="onboarding-step-text"
        tabindex="-1"
      >
        <button type="button" class="onboarding-card__close" aria-label="Tour beenden" title="Tour beenden" @click="endTour">
          <X :size="18" aria-hidden="true" />
        </button>
        <div class="onboarding-card__meta">
          <span>{{ currentStep.chapterTitle }}</span>
          <span>Schritt {{ stepIndex + 1 }} von {{ steps.length }}</span>
        </div>
        <div class="onboarding-progress" aria-hidden="true">
          <div class="onboarding-progress__bar" :style="{ width: ((stepIndex + 1) / steps.length) * 100 + '%' }" />
        </div>
        <h2 id="onboarding-step-title" class="onboarding-card__title">{{ currentStep.title }}</h2>
        <p id="onboarding-step-text" class="onboarding-card__text" v-html="formattedText" />
        <div v-if="currentStep.final" class="onboarding-card__actions onboarding-card__actions--end">
          <button ref="nextRef" type="button" class="btn-primary" @click="endTour">Schliessen</button>
        </div>
        <div v-else class="onboarding-card__actions">
          <button type="button" class="btn-secondary" :disabled="stepIndex === 0" @click="go(-1)">Zurück</button>
          <span v-if="waitingForClick" class="onboarding-card__hint">Klicke auf das markierte Element</span>
          <button v-else ref="nextRef" type="button" class="btn-primary" @click="go(1)">
            {{ stepIndex === steps.length - 1 ? 'Schliessen' : 'Weiter' }}
          </button>
        </div>
      </section>
    </div>
  </Teleport>
</template>

<script setup lang="ts">
import { computed, nextTick, onMounted, onUnmounted, ref, watch } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import { Compass, X } from 'lucide-vue-next'
import ErrorAlert from './ErrorAlert.vue'
import { formatApiError } from '../composables/useApi'
import { useOnboarding } from '../composables/useOnboarding'
import { useOnboardingContext } from '../composables/useOnboardingContext'
import { buildTourChapters, joinList, tourSteps } from '../utils/onboardingSteps'

const {
  tourActive, tourChapterId, tourStepIndex, promptVisible,
  startTour, endTour: endTourState, postponePrompt, dismissPrompt,
} = useOnboarding()
const { context, isMobile, loadContextData } = useOnboardingContext()
const router = useRouter()
const route = useRoute()

const promptBusy = ref(false)
const welcomeStartRef = ref<HTMLButtonElement | null>(null)
// Focus the start button so keyboard users can begin (Enter) or postpone (Esc) right away.
watch(promptVisible, async (visible) => {
  if (!visible) return
  await nextTick()
  welcomeStartRef.value?.focus({ preventScroll: true })
}, { immediate: true })
const promptError = ref<string | null>(null)
async function handleDismiss() {
  promptBusy.value = true
  promptError.value = null
  try { await dismissPrompt() } catch (e) { promptError.value = formatApiError(e) } finally { promptBusy.value = false }
}

const steps = computed(() => tourSteps(buildTourChapters(context.value), tourChapterId.value))
const stepIndex = computed(() => Math.min(tourStepIndex.value, Math.max(0, steps.value.length - 1)))
const currentStep = computed(() => steps.value[stepIndex.value] ?? null)

function escapeHtml(text: string) {
  return text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;')
}
/** Text built from the actions that are enabled on the page (see `actionsIntro`). */
const dynamicText = ref<string | null>(null)
// Step texts come from onboardingSteps.ts and data-tour-action attributes; only **bold** is formatted.
const formattedText = computed(() =>
  escapeHtml(dynamicText.value ?? currentStep.value?.text ?? '').replace(/\*\*(.+?)\*\*/g, '<strong>$1</strong>'),
)

// ── Highlight positioning ───────────────────────────────────────────────────
interface Rect { top: number; left: number; width: number; height: number }
const PAD = 6
const rect = ref<Rect | null>(null)
const targetEl = ref<HTMLElement | null>(null)
const cardRef = ref<HTMLElement | null>(null)
const nextRef = ref<HTMLButtonElement | null>(null)
const cardSize = ref({ width: 360, height: 220 })
let locateToken = 0
let frame = 0
let lastDirection = 1
let removeClickListener: (() => void) | null = null

/** The user has to click the highlighted element; only once it is found. */
/** True while looking for the element of a step that is skipped without it: the card stays hidden. */
const searching = ref(false)
const waitingForClick = computed(() => !!currentStep.value?.clickToContinue && !!targetEl.value)

function isDisabled(el: Element) {
  return el.matches(':disabled, [aria-disabled="true"]')
}

/** Skip a step whose element is disabled: it is never explained. */
function skipStep() {
  const next = stepIndex.value + lastDirection
  if (next < 0) { go(1); return }
  go(lastDirection)
}

function findTarget(names: string[] | undefined): HTMLElement | null {
  for (const name of names ?? []) {
    const selector = name.startsWith('[') ? name : `[data-tour="${name}"]`
    const els = document.querySelectorAll<HTMLElement>(selector)
    for (const el of els) {
      const r = el.getBoundingClientRect()
      if (r.width > 0 && r.height > 0) return el
    }
  }
  return null
}

function measure() {
  const el = targetEl.value
  if (!el || !el.isConnected) { rect.value = null; return }
  const r = el.getBoundingClientRect()
  const vw = window.innerWidth
  const vh = window.innerHeight
  const top = Math.max(0, r.top - PAD)
  const left = Math.max(0, r.left - PAD)
  const bottom = Math.min(vh, r.bottom + PAD)
  const right = Math.min(vw, r.right + PAD)
  rect.value = bottom > top && right > left ? { top, left, width: right - left, height: bottom - top } : null
  if (cardRef.value) cardSize.value = { width: cardRef.value.offsetWidth, height: cardRef.value.offsetHeight }
}

function scheduleMeasure() {
  cancelAnimationFrame(frame)
  frame = requestAnimationFrame(measure)
}

async function locate() {
  const token = ++locateToken
  const step = currentStep.value
  searching.value = false
  targetEl.value = null
  rect.value = null
  dynamicText.value = null
  removeClickListener?.()
  removeClickListener = null
  if (!step) return
  const stay = (step.stayIfVisible && !!findTarget(step.targets))
    || (!!step.routeMatch && new RegExp(step.routeMatch).test(route.path))
  if (!stay && route.path !== step.route) {
    try { await router.push(step.route) } catch { /* navigation guard redirected */ }
    // The router keeps the old scroll position; start the new page at the top.
    window.scrollTo({ top: 0 })
  }
  if (!step.targets?.length) { await nextTick(); measure(); return }
  // Pages load data asynchronously: wait up to 3s for the element, then show the text alone.
  // Layout-only elements (optional steps) are there right away or not at all; click
  // steps are skipped without their element, so the hidden card should not wait long.
  const deadline = Date.now() + (step.optional ? 400 : step.clickToContinue ? 1500 : 3000)
  searching.value = !!(step.clickToContinue || step.optional)
  while (token === locateToken && Date.now() < deadline) {
    const el = findTarget(step.targets)
    if (el) {
      if (isDisabled(el)) { skipStep(); return }
      if (step.actionsIntro) {
        const actions = [...el.querySelectorAll<HTMLElement>('[data-tour-action]')]
        if (actions.length) {
          const enabled = [...new Set(actions.filter((a) => !isDisabled(a)).map((a) => a.dataset.tourAction ?? ''))].filter(Boolean)
          if (!enabled.length) { skipStep(); return }
          dynamicText.value = `${step.actionsIntro}${joinList(enabled)}.`
        }
      }
      if (step.clickToContinue) {
        const onClick = () => {
          if (token !== locateToken) return
          // Let the click do its work (navigation, edit mode) before moving on.
          setTimeout(() => { if (token === locateToken) go(1) }, 0)
        }
        el.addEventListener('click', onClick, { capture: true, once: true })
        removeClickListener = () => el.removeEventListener('click', onClick, { capture: true })
      }
      el.scrollIntoView({ block: 'center', behavior: 'auto' })
      searching.value = false
      targetEl.value = el
      await nextTick()
      measure()
      return
    }
    await new Promise((r) => setTimeout(r, 100))
  }
  // A click step without its element cannot be done, an optional one is not shown on this layout.
  if (token === locateToken && (step.clickToContinue || step.optional)) skipStep()
  else if (token === locateToken) searching.value = false
}

const cardStyle = computed(() => {
  const r = rect.value
  if (!r || typeof window === 'undefined') return {}
  const vw = window.innerWidth
  const vh = window.innerHeight
  const { width, height } = cardSize.value
  const gap = 12
  if (isMobile.value) {
    // Bottom sheet, moved to the top when the highlighted element sits low.
    return r.top + r.height / 2 > vh / 2 ? { top: '12px', bottom: 'auto' } : { bottom: '12px', top: 'auto' }
  }
  let top: number
  if (r.top + r.height + gap + height <= vh) top = r.top + r.height + gap
  else if (r.top - gap - height >= 0) top = r.top - gap - height
  else top = Math.max(12, vh - height - 12)
  const left = Math.min(Math.max(12, r.left), Math.max(12, vw - width - 12))
  return { top: `${top}px`, left: `${left}px` }
})

function go(delta: number) {
  lastDirection = delta < 0 ? -1 : 1
  const next = stepIndex.value + delta
  if (next >= steps.value.length) { void endTour(); return }
  tourStepIndex.value = Math.max(0, next)
}

async function endTour() {
  await endTourState()
}

watch(
  () => [tourActive.value, currentStep.value?.id, currentStep.value?.route] as const,
  async ([active]) => {
    if (!active) return
    await locate()
    await nextTick()
    ;(nextRef.value ?? cardRef.value)?.focus({ preventScroll: true })
  },
  { immediate: true },
)

// Keep the spotlight on the element when the layout changes.
let resizeObserver: ResizeObserver | null = null
watch(targetEl, (el) => {
  resizeObserver?.disconnect()
  if (el && typeof ResizeObserver !== 'undefined') {
    resizeObserver = new ResizeObserver(scheduleMeasure)
    resizeObserver.observe(el)
  }
})

function onResize() {
  scheduleMeasure()
}

function onKeydown(e: KeyboardEvent) {
  if (!tourActive.value) return
  const t = e.target as HTMLElement | null
  if (t && (t.isContentEditable || /^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName)) && e.key !== 'Escape') return
  if (e.key === 'Escape') { e.preventDefault(); void endTour() }
  else if (e.key === 'ArrowRight' && !waitingForClick.value && !currentStep.value?.final) go(1)
  else if (e.key === 'ArrowLeft' && stepIndex.value > 0) go(-1)
}

onMounted(() => {
  window.addEventListener('resize', onResize)
  window.addEventListener('scroll', scheduleMeasure, true)
  window.addEventListener('keydown', onKeydown)
  void loadContextData()
})

onUnmounted(() => {
  window.removeEventListener('resize', onResize)
  window.removeEventListener('scroll', scheduleMeasure, true)
  window.removeEventListener('keydown', onKeydown)
  resizeObserver?.disconnect()
  removeClickListener?.()
  cancelAnimationFrame(frame)
})
</script>

<style scoped>
.onboarding-welcome,
.onboarding-card {
  position: fixed;
  z-index: 1301;
  width: min(380px, calc(100vw - 24px));
  background: var(--card-bg);
  color: var(--text-primary);
  border: 1px solid var(--border);
  border-radius: 14px;
  box-shadow: var(--shadow-lg);
  padding: 18px 18px 14px;
}
.onboarding-welcome-backdrop {
  position: fixed;
  inset: 0;
  z-index: 1300;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 16px;
  background: var(--modal-backdrop);
  animation: onboarding-fade 0.2s ease-out;
}
.onboarding-welcome {
  position: relative;
  width: min(440px, 100%);
  padding: 28px 24px 20px;
  text-align: center;
  border-top: 4px solid var(--accent);
  animation: onboarding-pop 0.25s ease-out;
}
.onboarding-welcome:focus { outline: none; }
.onboarding-welcome__icon {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 56px;
  height: 56px;
  margin-bottom: 12px;
  border-radius: 50%;
  background: var(--accent-bg);
  color: var(--accent);
}
.onboarding-welcome__title {
  margin: 0 0 8px;
  font-size: 1.35rem;
  font-weight: 700;
}
.onboarding-welcome__text {
  margin: 0 0 20px;
  font-size: 0.98rem;
  line-height: 1.5;
  color: var(--text-secondary);
}
.onboarding-welcome__actions {
  display: flex;
  flex-direction: column;
  gap: 10px;
}
.onboarding-welcome__start {
  width: 100%;
  padding-top: 10px;
  padding-bottom: 10px;
  font-size: 1rem;
}
.onboarding-welcome__secondary {
  display: flex;
  justify-content: center;
  flex-wrap: wrap;
  gap: 8px;
}
@keyframes onboarding-fade { from { opacity: 0; } to { opacity: 1; } }
@keyframes onboarding-pop { from { opacity: 0; transform: scale(0.96); } to { opacity: 1; transform: scale(1); } }
@media (prefers-reduced-motion: reduce) {
  .onboarding-welcome-backdrop,
  .onboarding-welcome { animation: none; }
}
.onboarding-card { pointer-events: auto; }
.onboarding-card:focus { outline: none; }
.onboarding-card--centered {
  top: 50%;
  left: 50%;
  transform: translate(-50%, -50%);
}
.onboarding-layer {
  position: fixed;
  inset: 0;
  z-index: 1300;
  /* Only the shades and the card catch clicks; the highlighted element stays clickable. */
  pointer-events: none;
}
.onboarding-shade {
  position: fixed;
  background: var(--modal-backdrop);
  pointer-events: auto;
}
.onboarding-blocker {
  position: fixed;
  pointer-events: auto;
  cursor: default;
}
.onboarding-ring {
  position: fixed;
  border: 2px solid var(--accent);
  border-radius: 10px;
  box-shadow: 0 0 0 4px var(--accent-bg);
  pointer-events: none;
  transition: top 0.15s, left 0.15s, width 0.15s, height 0.15s;
}
.onboarding-card__meta {
  padding-right: 28px;
  display: flex;
  justify-content: space-between;
  gap: 8px;
  font-size: 0.78rem;
  color: var(--text-muted);
}
.onboarding-progress {
  height: 4px;
  margin: 8px 0 12px;
  border-radius: 2px;
  background: var(--border);
  overflow: hidden;
}
.onboarding-progress__bar {
  height: 100%;
  background: var(--accent);
  transition: width 0.2s;
}
.onboarding-card__title {
  margin: 0 0 6px;
  font-size: 1.05rem;
  font-weight: 700;
}
.onboarding-card__text {
  margin: 0 0 14px;
  font-size: 0.92rem;
  line-height: 1.45;
  color: var(--text-secondary);
}
.onboarding-card__actions {
  display: flex;
  flex-wrap: wrap;
  justify-content: flex-end;
  gap: 8px;
}
.onboarding-card .onboarding-card__actions { justify-content: space-between; align-items: center; }
.onboarding-card .onboarding-card__actions--end { justify-content: flex-end; }
.onboarding-card__hint {
  font-size: 0.85rem;
  font-weight: 600;
  color: var(--accent);
}
.onboarding-card__close {
  position: absolute;
  top: 8px;
  right: 8px;
  display: inline-flex;
  padding: 4px;
  border: none;
  border-radius: 6px;
  background: none;
  color: var(--text-muted);
  cursor: pointer;
}
.onboarding-card__close:hover { color: var(--text-primary); background: var(--bg-hover); }

@media (max-width: 767px) {
  .onboarding-card:not(.onboarding-card--centered) {
    left: 12px;
    right: 12px;
    width: auto;
  }
}
</style>
