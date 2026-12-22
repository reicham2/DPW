export type Department = string;
export type UserRole = string;

export interface Program {
	id: string;
	activity_id: string;
	duration_minutes: number;
	title: string;
	description: string;
	responsible: string[];
}

export interface ProgramInput {
	duration_minutes: number;
	title: string;
	description: string;
	responsible: string[];
}

export interface MaterialItem {
	name: string;
	responsible?: string[];
}

export interface Activity {
	id: string;
	title: string;
	date: string; // "YYYY-MM-DD"
	start_time: string; // "HH:MM"
	end_time: string; // "HH:MM"
	goal: string;
	guiding_thread: string | null;
	location: string;
	responsible: string[];
	department: Department | null;
	material: MaterialItem[];
	tn_material: string[];
	siko_text: string | null;
	bad_weather_info: string | null;
	planned_participants_estimate: number | null;
	created_at: string;
	updated_at: string;
	programs: Program[];
}

export interface DeletedActivityRecord {
	activity: Activity;
	deleted_at: string;
	deleted_by: {
		id: string | null;
		display_name: string | null;
		email: string | null;
	};
}

export interface ActivityInput {
	title: string;
	date: string;
	start_time: string;
	end_time: string;
	goal: string;
	guiding_thread?: string | null;
	location: string;
	responsible: string[];
	department?: Department | null;
	material: MaterialItem[];
	tn_material: string[];
	siko_text?: string | null;
	bad_weather_info?: string | null;
	planned_participants_estimate?: number | null;
	programs: ProgramInput[];
}

export type EditSection =
	| 'title'
	| 'datetime'
	| 'location'
	| `program_${number}`
	| `material_${number}`
	| `tn_material_${number}`
	| 'guiding_thread'
	| 'siko'
	| 'goal_weather'
	| 'tpl_recipients'
	| 'tpl_cc'
	| 'tpl_name'
	| 'tpl_default'
	| 'tpl_subject'
	| 'tpl_body'
	| 'evt_tpl_name'
	| 'evt_tpl_default'
	| 'evt_tpl_title'
	| 'evt_tpl_body';

export interface SectionLock {
	section: EditSection;
	user: string;
	owner_id?: string;
}

export type WsEvent =
	| { event: 'created'; activity: Activity }
	| { event: 'updated'; activity: Activity }
	| { event: 'deleted'; id: string }
	| { event: 'template_updated'; template: MailTemplate }
	| { event: 'event_template_updated'; template: EventTemplate }
	| { event: 'event_template_deleted'; id: string; department: Department }
	| { event: 'notification'; notification: NotificationRecord }
	| { event: 'department_deleted'; name: string }
	| { event: 'role_deleted'; name: string }
	| { event: 'lock'; activity_id: string; section: EditSection; user: string; owner_id?: string }
	| { event: 'unlock'; activity_id: string; section: EditSection }
	| { event: 'editors'; activity_id: string; users: string[] }
	| { event: 'locks_state'; activity_id: string; locks: SectionLock[] }
	| { event: 'onboarding_assigned' }
	| { event: 'camp_changed'; camp_id: string; by: string; deleted?: boolean }
	| { event: 'features_updated'; features: Record<string, boolean | 'admin'> }
	| {
			event: 'maintenance_status';
			active: boolean;
			enabled: boolean;
			scheduled_now: boolean;
			message: string;
			scheduled_start: string;
			scheduled_end: string;
	  };

export type TimeDisplayMode = 'minutes' | 'clock';

export interface User {
	id: string;
	microsoft_oid: string;
	email: string;
	display_name: string;
	department: Department | null;
	role: UserRole;
	time_display_mode: TimeDisplayMode;
	proofreading_enabled: boolean;
	notify_material_assigned: boolean;
	notify_activity_assigned: boolean;
	notify_activity_reminder: boolean;
	activity_reminder_hours: 2 | 24 | 48;
	notify_program_assigned: boolean;
	notify_mail_own_activity: boolean;
	notify_mail_department: boolean;
	notify_channel_websocket: boolean;
	notify_channel_email: boolean;
	avatar_color: string;
	/** True until the user finishes or dismisses the guided onboarding tour. */
	onboarding_pending?: boolean;
	created_at: string;
	updated_at: string;
}

export type NotificationCategory =
	| 'activity_reminder'
	| 'material_assigned'
	| 'activity_assigned'
	| 'program_assigned'
	| 'mail_own_activity'
	| 'mail_department';

export interface NotificationRecord {
	id: string;
	user_id: string;
	category: NotificationCategory;
	title: string;
	message: string;
	link: string | null;
	payload: Record<string, unknown>;
	is_read: boolean;
	created_at: string;
}

export interface MailTemplate {
	id: string;
	name: string;
	department: Department;
	subject: string;
	body: string;
	recipients: string[];
	cc: string[];
	is_default: boolean;
	created_at: string;
	updated_at: string;
}

export interface EventTemplate {
	id: string;
	name: string;
	department: Department;
	title: string;
	body: string;
	is_default: boolean;
	created_at: string;
	updated_at: string;
}

export type EventTemplateChanges = Partial<Pick<EventTemplate, 'name' | 'title' | 'body' | 'is_default'>>;

export interface EventPublication {
	id: string;
	activity_id: string;
	published_by: string;
	title: string;
	body_html: string;
	wp_event_id: string | null;
	published_at: string;
}

export interface SentMail {
	id: string;
	activity_id: string;
	sender_id: string;
	sender_email: string;
	to_emails: string[];
	cc_emails: string[];
	subject: string;
	body_html: string;
	sent_at: string;
}

export interface MailDraft {
	id: string;
	activity_id: string;
	recipients: string[];
	cc: string[];
	subject: string;
	body_html: string;
	updated_by: string;
	updated_at: string;
}

export interface MailComposerFormContext {
	exists: boolean;
	public_slug: string | null;
}

export interface MailComposerContext {
	template: MailTemplate | null;
	templates?: MailTemplate[];
	form: MailComposerFormContext;
}

export interface Attachment {
	id: string;
	activity_id: string;
	filename: string;
	content_type: string;
	created_at: string;
}

export interface DepartmentRecord {
	name: string;
	color: string;
	midata_group_id?: string | null;
}

export interface LocationRecord {
	id: string;
	name: string;
	created_at: string;
	updated_at: string;
}

export interface MaterialNameRecord {
	id: string;
	name: string;
	created_at: string;
	updated_at: string;
}

export interface RoleRecord {
	name: string;
	color: string;
	sort_order: number;
}

export interface RolePermission {
	role: string;
	activity_read_scope: 'none' | 'same_dept' | 'all';
	activity_create_scope: 'none' | 'own_dept' | 'all';
	activity_edit_scope: 'none' | 'own' | 'same_dept' | 'all';
	mail_send_scope: 'none' | 'own' | 'same_dept' | 'all';
	mail_templates_scope: 'none' | 'own_dept' | 'all';
	form_scope: 'none' | 'own' | 'same_dept' | 'all';
	form_templates_scope: 'none' | 'own_dept' | 'all';
	event_templates_scope: 'none' | 'own_dept' | 'all';
	event_publish_scope: 'none' | 'own' | 'own_dept' | 'all';
	user_dept_scope: 'none' | 'own' | 'own_dept' | 'all';
	user_role_scope: 'none' | 'own' | 'own_dept' | 'all';
	locations_manage_scope: 'none' | 'all';
	materials_manage_scope: 'none' | 'all';
	ideenkiste_scope: 'none' | 'own_dept' | 'all';
	ideenkiste_add_scope: 'none' | 'own_dept' | 'all';
	ideenkiste_delete_scope: 'none' | 'own_dept' | 'all';
}

export interface IdeenkisteItem {
	id: string;
	title: string;
	duration_minutes: number;
	description: string;
	department: string | null;
	created_at: string;
	updated_at: string;
}

export interface IdeenkisteInput {
	title: string;
	duration_minutes: number;
	description: string;
	department?: string | null;
}

export interface MyPermissions extends RolePermission {
	dept_access: { department: string; can_read: boolean; can_write: boolean }[];
}

export interface RoleDeptAccess {
	role: string;
	department: string;
	can_read: boolean;
	can_write: boolean;
}

export interface AppSettingItem {
	key: string;
	env_name: string;
	is_secret: boolean;
	configured: boolean;
	locked_by_env: boolean;
	source: 'env' | 'db' | 'default';
	value?: string;
}

// ── Forms ─────────────────────────────────────────────────────────────────────

export type FormType = 'registration' | 'deregistration';
export type QuestionType =
	| 'section'
	| 'text_input'
	| 'single_choice'
	| 'multiple_choice'
	| 'dropdown';

export interface ChoiceOption {
	id: string;
	label: string;
}

export interface QuestionMetadata {
	// section
	subtitle?: string;
	// text_input
	multiline?: boolean;
	max_length?: number;
	// choice types
	choices?: ChoiceOption[];
}

export interface FormQuestion {
	id: string;
	form_id: string;
	question_text: string;
	question_type: QuestionType;
	position: number;
	is_required: boolean;
	metadata: QuestionMetadata;
	created_at: string;
}

export interface FormQuestionInput {
	question_text: string;
	question_type: QuestionType;
	position: number;
	is_required: boolean;
	metadata: QuestionMetadata;
}

export interface SignupForm {
	id: string;
	activity_id: string;
	public_slug: string;
	form_type: FormType;
	title: string;
	created_by: string;
	created_at: string;
	updated_at: string;
	questions: FormQuestion[];
}

export interface SignupFormInput {
	form_type: FormType;
	title: string;
	questions: FormQuestionInput[];
}

export interface FormResponseAnswer {
	question_id: string;
	answer_value: string;
}

export interface FormResponse {
	id: string;
	form_id: string;
	submission_mode: FormType;
	submitted_at: string;
	answers?: FormResponseAnswer[];
}

export interface FormSubmitPayload {
	answers: FormResponseAnswer[];
}

export interface FormTemplate {
	id: string;
	name: string;
	department: string;
	form_type: FormType;
	template_config: FormQuestionInput[];
	is_default: boolean;
	created_by: string;
	created_at: string;
	updated_at: string;
}

export interface FormStats {
	form_type: FormType;
	total: number;
	by_mode: Record<string, number>;
	registration_count?: number;
	deregistration_count?: number;
	expected_current?: number;
	questions: Record<
		string,
		{
			question_text: string;
			question_type: QuestionType;
			answers: Record<string, number>;
		}
	>;
}

export interface ActivityExpectedWeather {
	available: boolean;
	mode?: 'forecast' | 'seasonal-average' | 'frozen';
	temperature_c?: number;
	temperature_min_c?: number | null;
	temperature_max_c?: number | null;
	hourly_temps?: Array<{ ts_unix: number; temperature_c: number }>;
	hourly_rain_probability?: Array<{
		ts_unix: number;
		probability_percent: number;
	}>;
	rain_probability_percent?: number | null;
	weather_symbol?: 'sun' | 'partly-cloudy' | 'cloud' | 'rain' | 'snow' | null;
	season?: string | null;
	point_name?: string | null;
	postal_code?: string | null;
	source?: string;
	note?: string | null;
	error?: string;
}

// ── Camp planning (camp.<domain>) ─────────────────────────────────────────────

export type CampRole = 'manager' | 'member' | 'guest';
export type CampNumberingStyle = '1' | 'a' | 'A' | 'i' | 'I' | '-';

export interface CampSummary {
	id: string;
	title: string;
	short_title: string;
	motto: string;
	department: string | null;
	start_date: string | null;
	end_date: string | null;
	my_role: CampRole;
}

export interface Camp {
	id: string;
	title: string;
	short_title: string;
	motto: string;
	department: string | null;
	address_name: string;
	address_street: string;
	address_zipcode: string;
	address_city: string;
	created_by: string | null;
	created_at: string;
	updated_at: string;
}

export interface CampMember {
	user_id: string;
	role: CampRole;
	display_name: string;
	email: string;
	department: string | null;
	avatar_color: string;
}

export interface CampPeriod {
	id: string;
	camp_id: string;
	description: string;
	start_date: string;
	end_date: string;
}

export interface CampCategory {
	id: string;
	camp_id: string;
	short: string;
	name: string;
	color: string;
	numbering_style: CampNumberingStyle;
	position: number;
}

export interface CampProgressLabel {
	id: string;
	camp_id: string;
	title: string;
	position: number;
}

export interface CampStoryboardRow {
	time?: string;
	text?: string;
	responsible?: string;
}

export interface CampActivity {
	id: string;
	camp_id: string;
	category_id: string;
	progress_label_id: string | null;
	title: string;
	location: string;
	story: string;
	safety: string;
	notes: string;
	storyboard: CampStoryboardRow[];
	responsible_ids: string[];
	created_at: string;
	updated_at: string;
}

/** Minutes from 00:00 of the period's first day. */
export interface CampScheduleEntry {
	id: string;
	camp_id: string;
	activity_id: string;
	period_id: string;
	start_offset: number;
	end_offset: number;
}

export interface CampDayResponsible {
	period_id: string;
	day_offset: number;
	user_id: string;
}

export interface CampMaterialList {
	id: string;
	camp_id: string;
	name: string;
}

export interface CampMaterialItem {
	id: string;
	camp_id: string;
	list_id: string;
	activity_id: string | null;
	period_id: string | null;
	article: string;
	quantity: number | null;
	unit: string;
	done: boolean;
	created_at: string;
}

export interface CampFull {
	camp: Camp;
	my_role: CampRole;
	members: CampMember[];
	periods: CampPeriod[];
	categories: CampCategory[];
	progress_labels: CampProgressLabel[];
	activities: CampActivity[];
	schedule_entries: CampScheduleEntry[];
	day_responsibles: CampDayResponsible[];
	material_lists: CampMaterialList[];
	material_items: CampMaterialItem[];
	/** Lagerdraht; missing on servers before the feature. */
	posts?: CampPost[];
}

export interface CampPostImage {
	id: string;
	filename: string;
}

/**
 * A content block of a Lagerdraht post. `text` holds rich text (HTML, sanitized
 * on display); the plain-text types are older posts and allow **fett**, *kursiv*.
 */
export type CampPostBlock =
	| { type: 'text'; html: string }
	| { type: 'paragraph' | 'heading' | 'quote'; text: string }
	| { type: 'list'; items: string[] }
	| { type: 'images'; image_ids: string[] };

/** draht: the one Lagerdraht of a day; instagram: extra posts (caption and up to 10 images). */
export type CampPostKind = 'draht' | 'instagram';

/** Lagerdraht: one post (title, content blocks, images) for a day of a period. */
export interface CampPost {
	id: string;
	camp_id: string;
	period_id: string;
	day_offset: number;
	kind: CampPostKind;
	/** Preview image for the blog (one of the post's images); null = first gallery image. */
	cover_image_id?: string | null;
	/** Website (WordPress blog): '' never, 'pending', 'published' or 'failed'. */
	wp_status?: '' | 'pending' | 'published' | 'failed';
	wp_link?: string;
	wp_error?: string;
	wp_post_id?: string;
	wp_published_at?: string | null;
	/** Publication date in WordPress; in the future = scheduled. */
	wp_publish_at?: string | null;
	title: string;
	blocks: CampPostBlock[];
	created_by: string | null;
	author_name: string | null;
	created_at: string;
	updated_at: string;
	images: CampPostImage[];
}
