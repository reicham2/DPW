import { describe, expect, it } from 'vitest';
import { appTargets, isCampHost, isCampPath } from './campHost';

const loc = (hostname: string, port = '', protocol = 'https:') => ({ hostname, port, protocol });

describe('campHost', () => {
	it('detects the camp subdomain', () => {
		expect(isCampHost('camp.dpw.example.ch')).toBe(true);
		expect(isCampHost('dpw.example.ch')).toBe(false);
		expect(isCampHost('campus.example.ch')).toBe(false);
	});

	it('links DPWeb to the camp subdomain and back', () => {
		expect(appTargets(loc('dpw.example.ch'))).toEqual({
			dpw: '/',
			camp: 'https://camp.dpw.example.ch/camp',
		});
		expect(appTargets(loc('camp.dpw.example.ch', '8443'))).toEqual({
			dpw: 'https://dpw.example.ch:8443/',
			camp: '/camp',
		});
	});

	it('falls back to /camp where no subdomain is possible', () => {
		expect(appTargets(loc('localhost', '8000', 'http:'))).toEqual({ dpw: '/', camp: '/camp' });
		expect(appTargets(loc('192.168.1.20'))).toEqual({ dpw: '/', camp: '/camp' });
	});

	it('recognises camp routes', () => {
		expect(isCampPath('/camp')).toBe(true);
		expect(isCampPath('/camp/123/program')).toBe(true);
		expect(isCampPath('/campaign')).toBe(false);
		expect(isCampPath('/')).toBe(false);
	});
});
