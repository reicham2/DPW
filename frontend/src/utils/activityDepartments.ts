import type { Activity, Department } from '../types';

export function activityDepartments(activity: Pick<Activity, 'departments' | 'department' | 'linked_departments'>): Department[] {
	const departments = activity.departments?.length
		? activity.departments
		: [...(activity.department ? [activity.department] : []), ...(activity.linked_departments ?? [])];
	return [...new Set(departments)];
}
