import { describe, expect, it } from 'vitest';
import { isCampPath } from './campRoutes';

describe('campRoutes', () => {
	it('recognises camp routes', () => {
		expect(isCampPath('/camp')).toBe(true);
		expect(isCampPath('/camp/123/program')).toBe(true);
		expect(isCampPath('/campaign')).toBe(false);
		expect(isCampPath('/')).toBe(false);
	});
});
