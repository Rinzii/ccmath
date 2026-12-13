const assert = require('node:assert/strict')
const { createHash } = require('node:crypto')
const test = require('node:test')
const { prepareCandidate, prepareStable } = require('./release.cjs')

const repo = { owner: 'Rinzii', repo: 'ccmath' }
const previous = '8bc261c0fef8f62d652957feec2ba6a0dcbdd8d5'
const commit = '2012da96e827b6ad0d23ff09cbd25a7a441b7998'
const fix = 'f'.repeat(40)
const branch = 'release/0.4.x'
const base = 'review-base/v0.3.0'
const candidate = 'v0.4.0-rc.1'

function repository() {
	const refs = new Map([['heads/main', commit], ['tags/v0.3.0', previous]])
	const annotations = new Map()
	const releases = [{ tag_name: 'v0.3.0', prerelease: true, draft: false, published_at: '2026-07-05T17:20:54Z' }]
	const permissions = new Map([['reviewer', 'write']])
	const rules = []
	const runs = {
		'ci.yml': [{ event: 'push', conclusion: 'success' }],
		'codeql.yml': [{ event: 'workflow_dispatch', conclusion: 'success' }]
	}
	const assets = new Map([['ccmath-0.4.0.tar.gz', Buffer.from('archive')], ['SHA256SUMS', Buffer.from('checksums')]])
	const reviews = [{ user: { login: 'reviewer' }, state: 'APPROVED', commit_id: commit }]
	const review = {
		number: 149, state: 'open', draft: false, merged_at: null, html_url: 'https://github.com/Rinzii/ccmath/pull/149',
		head: { sha: commit, ref: branch, repo: { full_name: 'Rinzii/ccmath' } }, base: { sha: previous, ref: base }
	}

	const git = {
		async getRef({ ref }) {
			if (!refs.has(ref)) throw Object.assign(new Error('Unknown ref'), { status: 404 })

			const sha = refs.get(ref)
			return { data: { object: { sha, type: annotations.has(sha) ? 'tag' : 'commit' } } }
		},
		async createRef({ ref, sha }) {
			assert.ok(ref.startsWith('refs/'))
			assert.ok(!refs.has(ref.slice(5)))
			refs.set(ref.slice(5), sha)
			return git.getRef({ ref: ref.slice(5) })
		},
		async createTag({ tag, object, type }) {
			const sha = String(annotations.size + 1).padStart(40, '0')
			annotations.set(sha, { tag, sha, object: { sha: object, type } })
			return { data: annotations.get(sha) }
		},
		async getTag({ tag_sha }) {
			assert.ok(annotations.has(tag_sha))
			return { data: annotations.get(tag_sha) }
		}
	}

	const repos = {
		listReleases: () => releases,
		async getCollaboratorPermissionLevel({ username }) {
			return { data: { permission: permissions.get(username) ?? 'read' } }
		},
		async generateReleaseNotes({ previous_tag_name }) {
			return { data: { body: 'Changes since ' + previous_tag_name } }
		},
		async createRelease(target) {
			const draft = { ...target, id: 1, assets: [] }
			releases.push(draft)
			return { data: draft }
		},
		async uploadReleaseAsset({ release_id, name, data }) {
			const digest = 'sha256:' + createHash('sha256').update(data).digest('hex')
			const asset = { name, digest, state: 'uploaded' }
			releases.find(release => release.id === release_id).assets.push(asset)
			return { data: asset }
		},
		listTags: () => [...refs].filter(([ref]) => ref.startsWith('tags/')).map(([ref, sha]) => ({
			name: ref.slice(5), commit: { sha: annotations.get(sha)?.object.sha ?? sha }
		})),
		async compareCommitsWithBasehead({ basehead }) {
			const [start, end] = basehead.split('...')
			const history = [previous, commit, fix]
			const status = start === end ? 'identical' : history.indexOf(start) < history.indexOf(end) ? 'ahead' : 'behind'
			return { data: { status } }
		}
	}

	const pulls = {
		list: ({ head, base, state }) => {
			assert.equal(head, repo.owner + ':' + branch)
			assert.equal(state, 'open')
			return review.state === state && (!base || base === review.base.ref) ? [review] : []
		},
		listReviews: ({ pull_number }) => {
			assert.equal(pull_number, review.number)
			return reviews
		}
	}
	const actions = {
		listWorkflowRuns: ({ workflow_id, head_sha, branch: series }) => {
			assert.equal(head_sha, refs.get('heads/' + branch))
			assert.equal(series, branch)
			return runs[workflow_id]
		}
	}
	const github = {
		rest: { git, repos, pulls, actions },
		paginate: async (list, options) => list(options),
		async request(route, options) {
			assert.equal(route, 'GET /repos/{owner}/{repo}/rules/branches/{branch}')
			assert.equal(options.branch, branch)
			return { data: rules }
		}
	}
	const options = { github, repo, version: '0.4.0', commit }
	const prepare = (changes = {}) => prepareCandidate({ ...options, number: '1', branch: 'main', createRefs: true, ...changes })
	const promote = (changes = {}) => prepareStable({
		...options, branch, fromTag: false, promote: true, assets, groupChanges: body => body, ...changes
	})

	return { refs, annotations, releases, reviews, review, permissions, git, repos, runs, rules, prepare, promote }
}

test('preview uses the previous numbered release even when GitHub marks it as a prerelease', async () => {
	const { refs, annotations, prepare } = repository()
	const summary = await prepare({ createRefs: false })
	assert.ok(summary.includes(base))
	assert.ok(summary.includes(branch))
	assert.ok(summary.includes(candidate))
	assert.equal(refs.size, 2)
	assert.equal(annotations.size, 0)
})

test('the first review link compares the release branch against the frozen base', async () => {
	const { prepare, review } = repository()
	review.state = 'closed'
	const summary = await prepare()
	const link = summary.split('\n').find(line => line.includes('quick_pull=1'))
	const url = new URL(link.slice(link.indexOf('](') + 2, -1))
	assert.equal(url.pathname, '/Rinzii/ccmath/compare/' + base + '...' + branch)
	assert.equal(url.searchParams.get('title'), 'CCMath 0.4.0 Release Candidate')
	assert.ok(url.searchParams.get('body').includes('without merging'))
	assert.ok(!summary.includes('compare/main...'))
})

test('protected branch setup leaves no partial refs and resumes after an administrator creates the branch', async () => {
	const { refs, rules, git, prepare } = repository()
	rules.push({ type: 'creation' })
	const summary = await prepare({ createRefs: false })
	assert.ok(summary.includes('administrator'))
	assert.ok(summary.includes(commit))

	const { createRef } = git
	git.createRef = async options => {
		if (options.ref === 'refs/heads/' + branch) throw Object.assign(new Error('Protected'), { status: 422 })

		return createRef(options)
	}
	await assert.rejects(prepare(), error => error.message.includes(commit))
	assert.equal(refs.size, 2)

	refs.set('heads/' + branch, commit)
	await prepare({ branch })
	assert.ok(refs.has('tags/' + candidate))
})

test('invalid or outdated inputs cannot create refs', async () => {
	const { refs, prepare, promote } = repository()
	for (const number of ['0', '01', '-1', '1.5', '2/other']) {
		await assert.rejects(prepare({ number }), { message: 'Use a positive candidate number' })
	}

	await assert.rejects(prepare({ branch: 'release/0.3.x' }))
	await assert.rejects(prepare({ commit: fix }))
	await assert.rejects(prepare({ commit: previous }))
	await assert.rejects(promote())
	assert.equal(refs.size, 2)
})

test('an unreadable branch is not treated as missing', async () => {
	const { git, prepare, refs } = repository()
	git.getRef = async () => { throw Object.assign(new Error('Forbidden'), { status: 403 }) }
	await assert.rejects(prepare(), { message: 'Forbidden' })
	assert.equal(refs.size, 2)
})

test('rerunning a candidate preserves both branches and the annotated tag', async () => {
	const { refs, annotations, review, prepare } = repository()
	await prepare()
	refs.set('heads/main', previous)
	const summary = await prepare({ branch })
	assert.ok(summary.includes(review.html_url))
	assert.ok(summary.includes('compare/main...' + branch))

	assert.equal(refs.get('heads/' + base), previous)
	assert.equal(refs.get('heads/' + branch), commit)
	assert.equal(annotations.size, 1)

	const tag = annotations.get(refs.get('tags/' + candidate))
	assert.equal(tag.tag, candidate)
	assert.deepEqual(tag.object, { sha: commit, type: 'commit' })
})

for (const [ref, sha] of [['heads/' + base, commit], ['heads/' + branch, previous], ['tags/' + candidate, previous]]) {
	test('conflicting ' + ref + ' stops preparation before any writes', async () => {
		const { refs, annotations, prepare } = repository()
		refs.set(ref, sha)
		await assert.rejects(prepare(), error => error.message.includes(ref.slice(ref.indexOf('/') + 1)))
		assert.equal(refs.get(ref), sha)
		assert.equal(refs.size, 3)
		assert.equal(annotations.size, 0)
	})
}

test('promotion tags the approved commit and keeps the full release notes', async () => {
	const { refs, annotations, releases, prepare, promote } = repository()
	await prepare()
	releases.unshift({ tag_name: candidate, prerelease: true, draft: false, published_at: '2026-12-13T00:00:00Z' })
	const draft = await promote()
	assert.equal(draft.body, 'Changes since v0.3.0')
	assert.equal(draft.draft, true)
	assert.equal(draft.prerelease, false)
	assert.equal(draft.assets.length, 2)
	assert.equal(await promote({ fromTag: true, promote: false }), draft)
	assert.equal(draft.assets.length, 2)
	assert.equal(annotations.size, 2)

	const tag = annotations.get(refs.get('tags/v0.4.0'))
	assert.equal(tag.tag, 'v0.4.0')
	assert.deepEqual(tag.object, { sha: commit, type: 'commit' })
})

test('a new candidate keeps the review base and requires fresh approval after a fix', async () => {
	const { refs, annotations, review, reviews, prepare, promote } = repository()
	await prepare()
	await assert.rejects(prepare({ branch, number: '2' }))

	refs.set('heads/' + branch, fix)
	review.head.sha = fix
	await assert.rejects(prepare({ branch, commit: fix }))
	await prepare({ branch, commit: fix, number: '2' })
	await assert.rejects(prepare({ branch, commit: fix, number: '1' }))
	assert.equal(refs.get('heads/' + base), previous)
	assert.equal(annotations.get(refs.get('tags/' + candidate)).object.sha, commit)

	refs.set('heads/main', fix)
	await assert.rejects(promote({ commit: fix }))
	reviews.push({ ...reviews[0], state: 'CHANGES_REQUESTED' }, { ...reviews[0], commit_id: fix })
	assert.equal((await promote({ commit: fix })).body, 'Changes since v0.3.0')
	assert.equal(annotations.get(refs.get('tags/v0.4.0')).object.sha, fix)
	await assert.rejects(prepare({ branch, commit: fix, number: '3' }))
})

test('a manual draft cannot bypass promotion from the release branch', async () => {
	const { refs, prepare, promote } = repository()
	await prepare()
	await assert.rejects(promote({ promote: false }))
	await assert.rejects(promote({ branch: 'main' }))
	assert.ok(!refs.has('tags/v0.4.0'))
})

for (const [reason, change, expected] of [
	['unmerged fixes', ({ refs }) => refs.set('heads/main', previous), 'into main'],
	['missing previous release', ({ releases }) => releases.pop(), 'previous published release'],
	['moved release branch', ({ refs }) => refs.set('heads/' + branch, previous), 'no longer matches'],
	['stale review head', ({ review }) => { review.head.sha = previous }, 'review PR'],
	['closed review', ({ review }) => { review.state = 'closed' }, 'review PR'],
	['draft review', ({ review }) => { review.draft = true }, 'review PR'],
	['review from a fork', ({ review }) => { review.head.repo.full_name = 'fork/ccmath' }, 'review PR'],
	['read-only approval', ({ permissions }) => permissions.set('reviewer', 'read'), 'approval'],
	['missing release CI', ({ runs }) => { runs['ci.yml'] = [] }, 'ci.yml'],
	['PR checks alone', ({ runs }) => { runs['ci.yml'][0].event = 'pull_request' }, 'ci.yml'],
	['failed release CI', ({ runs }) => runs['ci.yml'].unshift({ event: 'push', conclusion: 'failure' }), 'ci.yml'],
	['pending CodeQL', ({ runs }) => { runs['codeql.yml'][0].conclusion = null }, 'codeql.yml'],
	['moved review base', ({ review }) => { review.base.sha = commit }, 'review PR'],
	['approval of an earlier commit', ({ reviews }) => { reviews[0].commit_id = previous }, 'approval'],
	['later change request', ({ reviews }) => reviews.push({ ...reviews[0], state: 'CHANGES_REQUESTED' }), 'approval'],
	['dismissed approval', ({ reviews }) => reviews.push({ ...reviews[0], state: 'DISMISSED' }), 'approval']
]) {
	test('promotion rejects ' + reason, async () => {
		const project = repository()
		await project.prepare()
		change(project)
		await assert.rejects(project.promote(), error => error.message.includes(expected))
		assert.ok(!project.refs.has('tags/v0.4.0'))
	})
}

test('releases without candidate tags still work from main', async () => {
	const { refs, promote } = repository()
	assert.equal((await promote({ branch: 'main', promote: false })).body, 'Changes since v0.3.0')
	assert.equal(refs.size, 2)
})

test('only reviewers with write access can block an approved candidate', async () => {
	const { permissions, reviews, prepare, promote } = repository()
	await prepare()
	permissions.set('reviewer', 'admin')
	reviews.push({ user: { login: 'reader' }, state: 'CHANGES_REQUESTED', commit_id: commit })
	assert.equal((await promote()).tag_name, 'v0.4.0')
})

test('lightweight release tags are rejected even without a candidate', async () => {
	const { refs, releases, promote } = repository()
	refs.set('tags/v0.4.0', commit)
	await assert.rejects(promote({ fromTag: true, promote: false }), { message: 'v0.4.0 must be an annotated tag' })
	await assert.rejects(promote({ promote: false }), { message: 'v0.4.0 must be an annotated tag' })
	assert.equal(releases.length, 1)
})

for (const [reason, change, expected] of [
	['prerelease draft', draft => { draft.prerelease = true }, 'prerelease'],
	['published release', draft => { draft.draft = false }, 'published'],
	['different target', draft => { draft.target_commitish = previous }, 'different commit'],
	['conflicting asset', draft => draft.assets.push({ name: 'SHA256SUMS', digest: 'sha256:bad' }), 'differs']
]) {
	test('promotion stops before any writes on a ' + reason, async () => {
		const { refs, releases, prepare, promote } = repository()
		await prepare()
		const draft = { tag_name: 'v0.4.0', target_commitish: commit, draft: true, assets: [] }
		change(draft)
		releases.push(draft)
		const before = structuredClone(draft)
		await assert.rejects(promote(), error => error.message.includes(expected))
		assert.deepEqual(draft, before)
		assert.ok(!refs.has('tags/v0.4.0'))
	})
}

test('failed notes and uploads leave the public tag untouched and the draft resumable', async () => {
	const { refs, releases, repos, prepare, promote } = repository()
	await prepare()
	const { generateReleaseNotes, uploadReleaseAsset } = repos
	repos.generateReleaseNotes = async () => { throw new Error('Notes failed') }
	await assert.rejects(promote(), { message: 'Notes failed' })
	assert.equal(releases.length, 1)
	assert.ok(!refs.has('tags/v0.4.0'))

	repos.generateReleaseNotes = generateReleaseNotes
	repos.uploadReleaseAsset = async asset => {
		if (asset.name === 'SHA256SUMS') throw new Error('Upload failed')

		return uploadReleaseAsset(asset)
	}
	await assert.rejects(promote(), { message: 'Upload failed' })
	assert.ok(!refs.has('tags/v0.4.0'))

	const draft = releases.at(-1)
	draft.body = 'Edited release notes'
	assert.equal(draft.assets.length, 1)
	repos.uploadReleaseAsset = uploadReleaseAsset
	await promote()
	assert.equal(draft.assets.length, 2)
	assert.equal(draft.body, 'Edited release notes')
	assert.ok(refs.has('tags/v0.4.0'))
})

test('a corrupt upload or a withdrawn approval stops tagging', async () => {
	const { refs, reviews, repos, prepare, promote } = repository()
	await prepare()
	const { uploadReleaseAsset } = repos
	repos.uploadReleaseAsset = async () => ({ data: { state: 'uploaded', digest: 'sha256:bad' } })
	await assert.rejects(promote(), error => error.message.includes('verify uploaded asset'))
	assert.ok(!refs.has('tags/v0.4.0'))

	repos.uploadReleaseAsset = async asset => {
		reviews[0].state = 'DISMISSED'
		return uploadReleaseAsset(asset)
	}
	await assert.rejects(promote(), error => error.message.includes('approval'))
	assert.ok(!refs.has('tags/v0.4.0'))
})
