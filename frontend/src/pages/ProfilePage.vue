<template>
  <div class="page-header">
    <h1 class="page-title">Mein Profil</h1>
  </div>

  <main class="page-content">
    <div class="profile-card">
      <div class="profile-identity">
        <div class="profile-avatar-large" :style="{ backgroundColor: form.avatar_color }">{{ initials }}</div>
        <div class="profile-identity-info">
          <span class="profile-identity-name">{{ user?.display_name }}</span>
          <DepartmentBadge v-if="form.department" :department="form.department" />
          <span v-else class="profile-dept-empty">Keine Stufe</span>
        </div>
      </div>

      <div class="profile-form">

        <div class="form-group">
          <label class="form-label">E-Mail</label>
          <input class="form-input form-input--readonly" type="text" :value="user?.email" readonly />
        </div>

        <div class="form-row-3" data-tour="profile-display">
          <div class="form-group">
            <label class="form-label">Zeitanzeige der Programmpunkte</label>
            <div class="time-mode-toggle" role="tablist">
              <button
                type="button"
                role="tab"
                :aria-selected="form.time_display_mode === 'minutes'"
                class="time-mode-pill"
                :class="{ 'time-mode-pill--active': form.time_display_mode === 'minutes' }"
                @click="form.time_display_mode = 'minutes'"
              >
                Minuten
              </button>
              <button
                type="button"
                role="tab"
                :aria-selected="form.time_display_mode === 'clock'"
                class="time-mode-pill"
                :class="{ 'time-mode-pill--active': form.time_display_mode === 'clock' }"
                @click="form.time_display_mode = 'clock'"
              >
                Uhrzeit
              </button>
            </div>
          </div>

          <div class="form-group">
            <label class="form-label form-label--with-info">
              Statistik-Anzeige auf Aktivität
              <span
                class="info-tip"
                tabindex="0"
                role="button"
                aria-label="Mehr Informationen"
                @click="statsInfoOpen = !statsInfoOpen"
                @blur="statsInfoOpen = false"
              >
                ?
                <span v-if="statsInfoOpen" class="info-tip__popover">
                  <strong>Seitlich:</strong> Die Statistik erscheint rechts neben der Aktivität, wenn der Bildschirm breit genug ist. Auf schmalen Bildschirmen wird sie automatisch aufklappbar.<br /><br />
                  <strong>Klappbar:</strong> Die Statistik ist immer über einen Knopf am rechten Rand zum Öffnen verfügbar – auch auf breiten Bildschirmen.
                </span>
              </span>
            </label>
            <div class="time-mode-toggle" role="tablist">
              <button
                type="button"
                role="tab"
                :aria-selected="statsDisplayMode === 'auto'"
                class="time-mode-pill"
                :class="{ 'time-mode-pill--active': statsDisplayMode === 'auto' }"
                @click="statsDisplayMode = 'auto'"
              >
                Seitlich
              </button>
              <button
                type="button"
                role="tab"
                :aria-selected="statsDisplayMode === 'always-drawer'"
                class="time-mode-pill"
                :class="{ 'time-mode-pill--active': statsDisplayMode === 'always-drawer' }"
                @click="statsDisplayMode = 'always-drawer'"
              >
                Klappbar
              </button>
            </div>
          </div>

          <div class="form-group">
            <label class="form-label">Erscheinungsbild</label>
            <div class="time-mode-toggle" role="tablist">
              <button
                type="button"
                role="tab"
                :aria-selected="themeMode === 'light'"
                class="time-mode-pill"
                :class="{ 'time-mode-pill--active': themeMode === 'light' }"
                @click="themeMode = 'light'"
              >
                Hell
              </button>
              <button
                type="button"
                role="tab"
                :aria-selected="themeMode === 'dark'"
                class="time-mode-pill"
                :class="{ 'time-mode-pill--active': themeMode === 'dark' }"
                @click="themeMode = 'dark'"
              >
                Dunkel
              </button>
            </div>
          </div>
        </div>

        <div class="form-group">
          <label class="notify-option">
            <input v-model="form.proofreading_enabled" type="checkbox" />
            <span>Integrierte Rechtschreibprüfung für Programmpunkte</span>
          </label>
          <p class="form-hint">Wenn deaktiviert, wird die Rechtschreibprüfung des Browsers verwendet.</p>
        </div>

        <div class="form-group">
          <label class="form-label">Avatar-Farbe</label>
          <div class="color-picker-row">
            <button
              v-for="color in avatarColors"
              :key="color"
              type="button"
              class="color-swatch"
              :class="{ 'color-swatch--active': form.avatar_color === color }"
              :style="{ backgroundColor: color }"
              @click="form.avatar_color = color"
            />
            <label
              class="color-swatch color-swatch--custom"
              :class="{ 'color-swatch--active': !avatarColors.includes(form.avatar_color) }"
              :style="{ backgroundColor: form.avatar_color }"
              title="Eigene Farbe wählen"
            >
              <input
                type="color"
                class="color-input-native"
                :value="form.avatar_color"
                @input="form.avatar_color = ($event.target as HTMLInputElement).value"
              />
              <span class="color-swatch-icon">✎</span>
            </label>
          </div>
          <div v-if="!avatarColors.includes(form.avatar_color)" class="color-hex-input-row">
            <input
              type="text"
              class="form-input color-hex-input"
              :value="form.avatar_color"
              maxlength="7"
              placeholder="#ff0000"
              @input="onHexInput($event)"
            />
            <span class="color-hex-preview" :style="{ backgroundColor: form.avatar_color }" />
          </div>
        </div>

        <div class="form-row-2" data-tour="profile-notify">
          <div class="form-group">
            <label class="form-label">Benachrichtigungen abonnieren</label>
            <label class="notify-option">
              <input v-model="form.notify_activity_assigned" type="checkbox" />
              <span>Aktivität dir zugewiesen</span>
            </label>
            <label class="notify-option">
              <input v-model="form.notify_activity_reminder" type="checkbox" />
              <span>Erinnerung an Aktivitäten deiner Stufe</span>
            </label>
            <label class="form-label" for="activity-reminder-hours">Erinnerung vor Beginn</label>
            <select id="activity-reminder-hours" v-model.number="form.activity_reminder_hours"
              class="form-input" :disabled="!form.notify_activity_reminder">
              <option :value="2">2 Stunden</option>
              <option :value="24">24 Stunden</option>
              <option :value="48">48 Stunden</option>
            </select>
            <label class="notify-option">
              <input v-model="form.notify_program_assigned" type="checkbox" />
              <span>Programmblock dir zugewiesen</span>
            </label>
            <label class="notify-option">
              <input v-model="form.notify_material_assigned" type="checkbox" />
              <span>Material an dich zugewiesen</span>
            </label>
            <label class="notify-option">
              <input v-model="form.notify_mail_own_activity" type="checkbox" />
              <span>Mail versendet für deine Aktivität</span>
            </label>
            <label class="notify-option">
              <input v-model="form.notify_mail_department" type="checkbox" />
              <span>Mail versendet in deiner Stufe</span>
            </label>
          </div>

          <div class="form-group">
            <label class="form-label">Benachrichtigungskanal</label>
            <label class="notify-option">
              <input v-model="form.notify_channel_websocket" type="checkbox" />
              <span>Browser / App</span>
            </label>
            <label class="notify-option">
              <input v-model="form.notify_channel_email" type="checkbox" />
              <span>E-Mail</span>
            </label>
            <p class="form-hint">
              Browser / App zeigt Benachrichtigungen im Browser und in der installierten PWA-App.
              Automatische Aktivitätserinnerungen werden nicht per E-Mail versendet.
            </p>
          </div>
        </div>

        <ErrorAlert :error="error" />
        <div v-if="saved" class="profile-success">Gespeichert!</div>
      </div>
    </div>

    <section class="profile-card profile-tour" data-tour="profile-tour" aria-labelledby="profile-tour-title">
      <div>
        <h2 id="profile-tour-title" class="profile-tour-title">Einführungstour</h2>
        <p class="form-hint">Lass dir DPWeb nochmals zeigen: die ganze Tour oder nur ein Kapitel.</p>
      </div>
      <div class="profile-tour-actions">
        <button type="button" class="btn-primary" :disabled="tourActive" @click="startTour(null)">
          <Compass :size="16" aria-hidden="true" />
          Ganze Tour starten
        </button>
        <button
          v-for="chapter in tourChapters"
          :key="chapter.id"
          type="button"
          class="btn-secondary"
          :disabled="tourActive"
          :title="chapter.description"
          @click="startTour(chapter.id)"
        >
          {{ chapter.title }}
        </button>
      </div>
    </section>
  </main>
</template>

<script setup lang="ts">
import { ref, computed, onMounted, watch, onUnmounted, nextTick } from 'vue'
import { user } from '../composables/useAuth'
import { apiFetch } from '../composables/useApi'
import { usePermissions } from '../composables/usePermissions'
import { requestBrowserNotificationPermission, syncPushSubscription } from '../composables/useNotifications'
import { statsDisplayMode, themeMode } from '../composables/useUserPrefs'
import { useOnboarding } from '../composables/useOnboarding'
import { Compass } from 'lucide-vue-next'
import { config } from '../config'
import ErrorAlert from '../components/ErrorAlert.vue'
import DepartmentBadge from '../components/DepartmentBadge.vue'
import type { User, TimeDisplayMode } from '../types'

const { myPermissions, fetchMyPermissions, departments: deptRecords, fetchDepartments, readableDepts, writableDepts } = usePermissions()
const { tourActive, startTour } = useOnboarding()

// Chapter list for restarting single parts of the tour. The tour definitions are
// loaded on demand so they are not part of the regular page bundle.
const tourChapters = ref<{ id: string; title: string; description: string }[]>([])
async function loadTourChapters() {
  try {
    const { buildTourChapters } = await import('../utils/onboardingSteps')
    tourChapters.value = buildTourChapters({
      permissions: myPermissions.value,
      readableDeptCount: readableDepts(user.value?.department).length,
      writableDeptCount: writableDepts(user.value?.department).length,
      wpPublishingEnabled: !!config.WP_PUBLISHING_ENABLED,
      publicBaseUrlConfigured: !!(config.PUBLIC_BASE_URL || '').trim(),
      isMobile: window.innerWidth < 768,
      sampleActivityId: null,
    }).map(({ id, title, description }) => ({ id, title, description }))
  } catch {
    tourChapters.value = []
  }
}

const avatarColors = [
  '#4f8cff', '#6c5ce7', '#e84393', '#fd79a8',
  '#e17055', '#fdcb6e', '#00b894', '#0984e3',
  '#636e72', '#2d3436',
]

const form = ref({
  department:   user.value?.department   ?? '',
  time_display_mode: (user.value?.time_display_mode ?? 'minutes') as TimeDisplayMode,
  proofreading_enabled: user.value?.proofreading_enabled ?? true,
  avatar_color: user.value?.avatar_color ?? '#4f8cff',
  notify_material_assigned: user.value?.notify_material_assigned ?? true,
  notify_activity_assigned: user.value?.notify_activity_assigned ?? true,
  notify_activity_reminder: user.value?.notify_activity_reminder ?? true,
  activity_reminder_hours: user.value?.activity_reminder_hours ?? 24,
  notify_program_assigned: user.value?.notify_program_assigned ?? true,
  notify_mail_own_activity: user.value?.notify_mail_own_activity ?? true,
  notify_mail_department: user.value?.notify_mail_department ?? true,
  notify_channel_websocket: user.value?.notify_channel_websocket ?? true,
  notify_channel_email: user.value?.notify_channel_email ?? false,
})
const saving = ref(false)
const saved  = ref(false)
const error  = ref<string | null>(null)
const statsInfoOpen = ref(false)

const initials = computed(() => {
  const name = user.value?.display_name || ''
  const words = name.split(' ').filter(Boolean)
  if (words.length === 1) return name.slice(0, 2).toUpperCase()
  return words.slice(0, 2).map(w => w[0].toUpperCase()).join('')
})

function onHexInput(e: Event) {
  const val = (e.target as HTMLInputElement).value
  if (/^#[0-9a-fA-F]{6}$/.test(val)) {
    form.value.avatar_color = val
  }
}

let initialLoaded = false
let debounceTimer: ReturnType<typeof setTimeout> | null = null

onMounted(async () => {
  if (user.value) {
    form.value.department   = user.value.department ?? ''
    form.value.time_display_mode = user.value.time_display_mode ?? 'minutes'
    form.value.proofreading_enabled = user.value.proofreading_enabled ?? true
    form.value.avatar_color = user.value.avatar_color ?? '#4f8cff'
    form.value.notify_material_assigned = user.value.notify_material_assigned ?? true
    form.value.notify_activity_assigned = user.value.notify_activity_assigned ?? true
    form.value.notify_activity_reminder = user.value.notify_activity_reminder ?? true
    form.value.activity_reminder_hours = user.value.activity_reminder_hours ?? 24
    form.value.notify_program_assigned = user.value.notify_program_assigned ?? true
    form.value.notify_mail_own_activity = user.value.notify_mail_own_activity ?? true
    form.value.notify_mail_department = user.value.notify_mail_department ?? true
    form.value.notify_channel_websocket = user.value.notify_channel_websocket ?? true
    form.value.notify_channel_email = user.value.notify_channel_email ?? false
  }
  await nextTick()
  initialLoaded = true
  await Promise.all([fetchMyPermissions(), fetchDepartments()])
  await loadTourChapters()
})

onUnmounted(() => {
  if (debounceTimer) clearTimeout(debounceTimer)
})

watch(form, () => {
  if (!initialLoaded) return
  if (debounceTimer) clearTimeout(debounceTimer)
  debounceTimer = setTimeout(save, 500)
}, { deep: true })

async function save() {
  saving.value = true
  saved.value  = false
  error.value  = null
  try {
    const res = await apiFetch('/api/me', {
      method: 'PATCH',
      body: JSON.stringify({
        department:   form.value.department || null,
        time_display_mode: form.value.time_display_mode,
        proofreading_enabled: form.value.proofreading_enabled,
        avatar_color: form.value.avatar_color,
        notify_material_assigned: form.value.notify_material_assigned,
        notify_activity_assigned: form.value.notify_activity_assigned,
        notify_activity_reminder: form.value.notify_activity_reminder,
        activity_reminder_hours: form.value.activity_reminder_hours,
        notify_program_assigned: form.value.notify_program_assigned,
        notify_mail_own_activity: form.value.notify_mail_own_activity,
        notify_mail_department: form.value.notify_mail_department,
        notify_channel_websocket: form.value.notify_channel_websocket,
        notify_channel_email: form.value.notify_channel_email,
      }),
    })
    if (!res.ok) throw new Error(await res.text())
    const updated: User = await res.json()
    if (user.value) Object.assign(user.value, updated)

    if (form.value.notify_channel_websocket) {
      await requestBrowserNotificationPermission()
    }
    await syncPushSubscription(form.value.notify_channel_websocket)
    saved.value = true
    setTimeout(() => { saved.value = false }, 2000)
  } catch (e) {
    error.value = String(e)
  } finally {
    saving.value = false
  }
}
</script>

<style scoped>
.profile-tour {
  margin-top: 20px;
  gap: 14px;
}
.profile-tour-title {
  font-size: 1.05rem;
  font-weight: 700;
  color: var(--text-primary);
  margin: 0 0 4px;
}
.profile-tour-actions {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
}
.profile-tour-actions button {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}
.page-header {
  padding: 32px 24px 0;
  max-width: 860px;
  margin: 0 auto;
}
.page-title {
  font-size: 1.5rem;
  font-weight: 700;
  color: var(--text-primary);
  margin: 0;
}
.page-content {
  padding: 24px;
  max-width: 860px;
  margin: 0 auto;
}
.profile-card {
  background: var(--card-bg);
  border-radius: 14px;
  padding: 32px;
  box-shadow: var(--card-shadow);
  display: flex;
  flex-direction: column;
  gap: 28px;
}
.profile-identity {
  display: flex;
  align-items: center;
  gap: 16px;
}
.profile-identity-info {
  display: flex;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
}
.profile-identity-name {
  font-size: 1.25rem;
  font-weight: 700;
  color: var(--text-primary);
}
.profile-avatar-large {
  width: 56px;
  height: 56px;
  border-radius: 50%;
  background: var(--accent);
  color: var(--btn-primary-color);
  font-size: 1.3rem;
  font-weight: 700;
  display: flex;
  align-items: center;
  justify-content: center;
  letter-spacing: 1px;
  flex-shrink: 0;
}
.profile-form {
  width: 100%;
  display: flex;
  flex-direction: column;
  gap: 18px;
}
.form-row-2 {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 18px;
}
.form-row-3 {
  display: grid;
  grid-template-columns: 1fr 1fr 1fr;
  gap: 18px;
}
@media (max-width: 599px) {
  .form-row-2,
  .form-row-3 {
    grid-template-columns: 1fr;
  }
}
.form-group {
  display: flex;
  flex-direction: column;
  gap: 6px;
}
.form-label {
  font-size: 0.85rem;
  font-weight: 600;
  color: var(--text-secondary);
}
.form-input {
  padding: 10px 12px;
  border: 1.5px solid var(--input-border);
  border-radius: 8px;
  font-size: 0.95rem;
  color: var(--input-color);
  background: var(--input-bg);
  outline: none;
  transition: border-color 0.15s;
  width: 100%;
  box-sizing: border-box;
}
.form-input:focus {
  border-color: var(--accent);
}
.form-input--readonly {
  background: var(--input-readonly-bg);
  color: var(--input-readonly-color);
  cursor: default;
}
.btn-primary {
  padding: 11px 24px;
  background: var(--btn-primary-bg);
  color: #fff;
  border: none;
  border-radius: 8px;
  font-size: 0.95rem;
  font-weight: 600;
  cursor: pointer;
  transition: background 0.15s;
  align-self: flex-start;
}
.btn-primary:hover:not(:disabled) {
  background: var(--btn-primary-bg-hover);
}
.btn-primary:disabled {
  opacity: 0.6;
  cursor: default;
}
.form-hint {
  font-size: 0.78rem;
  color: var(--text-subtle);
  margin: 2px 0 0;
}
.profile-dept-readonly {
  display: flex;
  align-items: center;
  min-height: 40px;
  padding: 8px 12px;
  border: 1.5px solid var(--input-border);
  border-radius: 8px;
  background: var(--input-readonly-bg);
}
.profile-dept-empty {
  color: var(--text-muted);
  font-size: 0.88rem;
}
.profile-error {
  color: var(--error-color);
  font-size: 0.875rem;
  background: var(--error-bg);
  border-radius: 6px;
  padding: 8px 12px;
}
.time-mode-toggle {
  display: inline-flex;
  align-items: center;
  gap: 0;
  padding: 4px;
  background: var(--bg-hover);
  border-radius: 999px;
  align-self: flex-start;
}
.time-mode-pill {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 8px 18px;
  border: none;
  background: transparent;
  color: var(--text-secondary);
  font-size: 0.9rem;
  font-weight: 500;
  border-radius: 999px;
  cursor: pointer;
  transition: background 0.15s, color 0.15s, box-shadow 0.15s;
}
.time-mode-pill:hover:not(.time-mode-pill--active) {
  color: var(--text-primary);
}
.time-mode-pill--active {
  background: var(--accent-bg);
  color: var(--text-primary);
  box-shadow: var(--shadow-sm);
}
.time-mode-check {
  color: var(--accent);
  font-weight: 700;
}
.profile-success {
  color: var(--success-color);
  font-size: 0.875rem;
  background: var(--success-bg);
  border-radius: 6px;
  padding: 8px 12px;
}

.notify-option {
  display: flex;
  align-items: center;
  gap: 8px;
  color: var(--text-secondary);
  font-size: 0.9rem;
}

.notify-option input {
  width: 16px;
  height: 16px;
}

.form-label--with-info {
  display: inline-flex;
  align-items: center;
  gap: 8px;
}
.info-tip {
  position: relative;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 18px;
  height: 18px;
  font-size: 0.72rem;
  font-weight: 700;
  color: var(--text-secondary);
  background: var(--border);
  border-radius: 50%;
  cursor: pointer;
  user-select: none;
  transition: background 0.15s, color 0.15s;
  outline: none;
}
.info-tip:hover,
.info-tip:focus {
  background: var(--accent);
  color: var(--btn-primary-color);
}
.info-tip__popover {
  position: absolute;
  top: calc(100% + 6px);
  left: 0;
  z-index: 20;
  width: min(280px, 78vw);
  padding: 10px 12px;
  background: #1f2937;
  color: #f9fafb;
  font-size: 0.8rem;
  font-weight: 400;
  line-height: 1.45;
  border-radius: 8px;
  box-shadow: 0 8px 24px rgba(0, 0, 0, 0.18);
  text-align: left;
  cursor: default;
}
.info-tip__popover strong {
  color: #fff;
  font-weight: 700;
}
.info-tip__popover::before {
  content: '';
  position: absolute;
  top: -5px;
  left: 6px;
  width: 10px;
  height: 10px;
  background: #1f2937;
  transform: rotate(45deg);
}
.color-picker-row {
  display: flex;
  gap: 8px;
  flex-wrap: wrap;
}
.color-swatch {
  width: 32px;
  height: 32px;
  border-radius: 50%;
  border: 3px solid transparent;
  cursor: pointer;
  transition: transform 0.15s ease, border-color 0.15s ease;
}
.color-swatch:hover {
  transform: scale(1.15);
}
.color-swatch--active {
  border-color: var(--text-primary);
  transform: scale(1.15);
}
.color-swatch--custom {
  position: relative;
  overflow: hidden;
  cursor: pointer;
}
.color-input-native {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  opacity: 0;
  cursor: pointer;
  border: none;
  padding: 0;
}
.color-swatch-icon {
  font-size: 0.75rem;
  color: #fff;
  text-shadow: 0 1px 2px rgba(0,0,0,0.4);
  pointer-events: none;
}
.color-hex-input-row {
  display: flex;
  align-items: center;
  gap: 8px;
  margin-top: 8px;
}
.color-hex-input {
  width: 100px;
  font-family: monospace;
  font-size: 0.85rem;
}
.color-hex-preview {
  width: 24px;
  height: 24px;
  border-radius: 4px;
  border: 1px solid var(--border-subtle);
}
</style>
