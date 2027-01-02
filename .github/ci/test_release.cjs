const assert = require('node:assert/strict')
const { createHash } = require('node:crypto')
const test = require('node:test')
const { prepareCandidate, prepareStable, dispatchRelease } = require('./release.cjs')

const repo = { owner: 'Rinzii', repo: 'ccmath' }
const previous = '8bc261c0fef8f62d652957feec2ba6a0dcbdd8d5'
const commit = '2012da96e827b6ad0d23ff09cbd25a7a441b7998'
const fix = 'f'.repeat(40)
const merge = 'a'.repeat(40)
const branch = 'candidate/0.4.0-RC1'
const base = 'release/0.4.x'

function repository() {
	const refs = new Map([['heads/main', commit], ['tags/v0.3.0', previous]])
	const annotations = new Map()
	const releases = [{ tag_name: 'v0.3.0', prerelease: true, draft: false, published_at: '2026-07-05T17:20:54Z' }]
	const permissions = new Map([['reviewer', 'write']])
	const rules = []
	const dispatches = []
	const runs = {
		'ci.yml': [{ event: 'push', conclusion: 'success' }],
		'documentation.yml': [{ event: 'push', conclusion: 'success' }],
		'codeql.yml': [{ event: 'push', conclusion: 'success' }]
	}
	const assets = new Map([['ccmath-0.4.0.tar.gz', Buffer.from('archive')], ['SHA256SUMS', Buffer.from('checksums')]])
	const reviews = [{ user: { login: 'reviewer' }, state: 'APPROVED', commit_id: commit }]
	const review = {
		number: 149, state: 'open', draft: false, merged_at: null, html_url: 'https://github.com/Rinzii/ccmath/pull/149',
		head: { sha: commit, ref: branch, repo: { full_name: 'Rinzii/ccmath' } }, base: { sha: previous, ref: base }
	}

	const merged = { parents: [], tree: {} }
	function mergeCandidate() {
		review.state = 'closed'
		review.merged_at = '2026-12-31T22:00:00Z'
		review.merge_commit_sha = merge
		merged.parents = [{ sha: previous }, { sha: review.head.sha }]
		merged.tree = { sha: review.head.sha + '-tree' }
		refs.set('heads/' + base, merge)
	}

	const git = {
		async getCommit({ commit_sha }) {
			return { data: commit_sha === merge ? merged : { tree: { sha: commit_sha + '-tree' } } }
		},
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
			return review.state === state && (!base || base === review.base.ref) && (!head || head === repo.owner + ':' + review.head.ref)
				? [review] : []
		},
		listReviews: ({ pull_number }) => {
			assert.equal(pull_number, review.number)
			return reviews
		}
	}
	const actions = {
		listWorkflowRuns: ({ workflow_id, head_sha, branch: series }) => {
			assert.equal(head_sha, merge)
			assert.equal(series, base)
			return runs[workflow_id]
		},
		async createWorkflowDispatch(request) {
			dispatches.push(request)
		}
	}
	const github = {
		rest: { git, repos, pulls, actions },
		paginate: async (list, options) => list(options),
		async request(route, options) {
			assert.equal(route, 'GET /repos/{owner}/{repo}/rules/branches/{branch}')
			assert.equal(options.branch, base)
			return { data: rules }
		}
	}
	const options = { github, repo, version: '0.4.0', commit }
	const prepare = (changes = {}) => prepareCandidate({ ...options, number: '1', branch: 'main', createRefs: true, ...changes })
	const promote = async (changes = {}) => (await prepareStable({
		...options, commit: merge, branch: base, fromTag: false, assets, groupChanges: body => body, ...changes
	})).release
	const dispatch = () => dispatchRelease({ github, repo, branch: base, commit: merge })

	return { refs, annotations, releases, review, reviews, permissions, merged, git, repos, runs, rules, prepare, mergeCandidate, dispatch, dispatches, promote }
}

test('preview uses the previous numbered release even when GitHub marks it as a prerelease', async () => {
	const { refs, annotations, prepare } = repository()
	const summary = await prepare({ createRefs: false })
	assert.ok(summary.includes(base))
	assert.ok(summary.includes(branch))
	assert.equal(refs.size, 2)
	assert.equal(annotations.size, 0)
})

test('the first review link merges the candidate into the release series', async () => {
	const { prepare, review } = repository()
	review.state = 'closed'
	const summary = await prepare()
	const link = summary.split('\n').find(line => line.includes('quick_pull=1'))
	const url = new URL(link.slice(link.indexOf('](') + 2, -1))
	assert.equal(url.pathname, '/Rinzii/ccmath/compare/' + base + '...' + branch)
	assert.equal(url.searchParams.get('title'), 'CCMath 0.4.0 Release Candidate')
	assert.equal(url.searchParams.get('body'), '')
	assert.ok(!summary.includes('compare/main...'))
})

test('protected branch setup leaves no partial refs and resumes after an administrator creates the branch', async () => {
	const { refs, rules, git, prepare } = repository()
	rules.push({ type: 'creation' })
	const summary = await prepare({ createRefs: false })
	assert.ok(summary.includes('administrator'))
	assert.ok(summary.includes('create ' + base + ' at ' + previous))

	const { createRef } = git
	git.createRef = async options => {
		if (options.ref === 'refs/heads/' + base) throw Object.assign(new Error('Protected'), { status: 422 })

		return createRef(options)
	}
	await assert.rejects(prepare(), error => error.message.includes(previous))
	assert.equal(refs.size, 2)

	refs.set('heads/' + base, previous)
	await prepare()
	assert.equal(refs.get('heads/' + branch), commit)
	assert.equal(refs.size, 4)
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

test('rerunning a candidate preserves both branches without creating tags', async () => {
	const { refs, annotations, review, prepare } = repository()
	await prepare()
	refs.set('heads/main', previous)
	const summary = await prepare({ branch })
	assert.ok(summary.includes(review.html_url))
	assert.ok(summary.includes('compare/main...' + branch))

	assert.equal(refs.get('heads/' + base), previous)
	assert.equal(refs.get('heads/' + branch), commit)
	assert.equal(annotations.size, 0)
	assert.equal(refs.size, 4)
})

for (const [ref, sha] of [['heads/' + base, commit], ['heads/' + branch, previous], ['tags/v0.4.0', previous]]) {
	test('conflicting ' + ref + ' stops preparation before any writes', async () => {
		const { refs, annotations, prepare } = repository()
		refs.set(ref, sha)
		await assert.rejects(prepare(), error => error.message.includes(ref.slice(ref.indexOf('/') + 1)))
		assert.equal(refs.get(ref), sha)
		assert.equal(refs.size, 3)
		assert.equal(annotations.size, 0)
	})
}

test('promotion tags the merged release and keeps the full release notes', async () => {
	const { refs, annotations, releases, prepare, mergeCandidate, dispatch, dispatches, promote } = repository()
	await prepare()
	await assert.rejects(promote())
	mergeCandidate()
	await dispatch()
	assert.deepEqual(dispatches, [{
		...repo, workflow_id: 'prepare-release.yml', ref: base, inputs: { version: 'v0.4.0', merge_sha: merge }
	}])
	releases.unshift({ tag_name: 'v0.4.0-rc.1', prerelease: true, draft: false, published_at: '2026-12-13T00:00:00Z' })
	const draft = await promote()
	assert.equal(draft.target_commitish, merge)
	assert.equal(draft.body, 'Changes since v0.3.0')
	assert.equal(draft.draft, true)
	assert.equal(draft.prerelease, false)
	assert.equal(draft.assets.length, 2)
	refs.delete('heads/' + branch)
	assert.equal(await promote({ fromTag: true }), draft)
	assert.equal(draft.assets.length, 2)
	assert.equal(annotations.size, 1)

	const tag = annotations.get(refs.get('tags/v0.4.0'))
	assert.equal(tag.tag, 'v0.4.0')
	assert.deepEqual(tag.object, { sha: merge, type: 'commit' })
})

test('a new candidate keeps the release base and requires the latest fix to be merged', async () => {
	const { refs, annotations, review, reviews, mergeCandidate, prepare, promote } = repository()
	await prepare()
	await assert.rejects(prepare({ branch, number: '2' }))

	const next = 'candidate/0.4.0-RC2'
	refs.set('heads/' + next, fix)
	review.head.ref = next
	review.head.sha = fix
	await assert.rejects(prepare({ branch, commit: fix }))
	await prepare({ branch: next, commit: fix, number: '2' })
	await assert.rejects(prepare({ branch, commit: fix, number: '1' }))
	assert.equal(refs.get('heads/' + base), previous)
	assert.equal(refs.get('heads/' + branch), commit)
	assert.equal(annotations.size, 0)

	refs.set('heads/main', fix)
	await assert.rejects(promote())
	reviews.push({ ...reviews[0], state: 'CHANGES_REQUESTED' }, { ...reviews[0], commit_id: fix })
	mergeCandidate()
	assert.equal((await promote()).body, 'Changes since v0.3.0')
	assert.equal(annotations.get(refs.get('tags/v0.4.0')).object.sha, merge)
	await assert.rejects(prepare({ commit: fix, number: '3' }))
})

test('a manual draft cannot bypass promotion from the release branch', async () => {
	const { refs, prepare, mergeCandidate, promote } = repository()
	await prepare()
	mergeCandidate()
	await assert.rejects(promote({ commit }))
	await assert.rejects(promote({ branch: 'main' }))
	assert.ok(!refs.has('tags/v0.4.0'))
})

for (const [reason, change, expected] of [
	['unmerged fixes', ({ refs }) => refs.set('heads/main', previous), 'into main'],
	['missing previous release', ({ releases }) => releases.pop(), 'previous published release'],
	['moved release branch', ({ refs }) => refs.set('heads/' + base, previous), 'no longer matches'],
	['stale candidate', ({ review }) => { review.head.sha = previous }, 'parents'],
	['closed without merging', ({ review }) => { review.merged_at = null }, 'merged'],
	['other merge', ({ review }) => { review.merge_commit_sha = fix }, 'merged'],
	['candidate from a fork', ({ review }) => { review.head.repo.full_name = 'fork/ccmath' }, 'merged'],
	['wrong source branch', ({ review }) => { review.head.ref = 'main' }, 'merged'],
	['read-only approval', ({ permissions }) => permissions.set('reviewer', 'read'), 'approval'],
	['approval of an earlier commit', ({ reviews }) => { reviews[0].commit_id = previous }, 'approval'],
	['later change request', ({ reviews }) => reviews.push({ ...reviews[0], state: 'CHANGES_REQUESTED' }), 'approval'],
	['dismissed approval', ({ reviews }) => { reviews[0].state = 'DISMISSED' }, 'approval'],
	['missing release CI', ({ runs }) => { runs['ci.yml'] = [] }, 'ci.yml'],
	['PR checks alone', ({ runs }) => { runs['ci.yml'][0].event = 'pull_request' }, 'ci.yml'],
	['failed release CI', ({ runs }) => runs['ci.yml'].unshift({ event: 'push', conclusion: 'failure' }), 'ci.yml'],
	['pending CodeQL', ({ runs }) => { runs['codeql.yml'][0].conclusion = null }, 'codeql.yml'],
	['wrong first parent', ({ merged }) => { merged.parents[0].sha = fix }, 'parents'],
	['wrong second parent', ({ merged }) => { merged.parents[1].sha = previous }, 'parents'],
	['squash merge', ({ merged }) => merged.parents.pop(), 'parents'],
	['altered merge tree', ({ merged }) => { merged.tree.sha = 'changed' }, 'tree']
]) {
	test('promotion rejects ' + reason, async () => {
		const project = repository()
		await project.prepare()
		project.mergeCandidate()
		change(project)
		await assert.rejects(project.promote(), error => error.message.includes(expected))
		assert.ok(!project.refs.has('tags/v0.4.0'))
		assert.ok(!project.releases.some(release => release.draft))
	})
}

test('direct drafts cannot bypass candidate review', async () => {
	const { refs, promote } = repository()
	await assert.rejects(promote({ branch: 'main' }))
	await assert.rejects(promote())
	assert.equal(refs.size, 2)
})

test('automatic promotion waits for both release checks and ignores an already tagged merge', async () => {
	const { runs, mergeCandidate, dispatch, dispatches, prepare, promote } = repository()
	await prepare()
	mergeCandidate()
	runs['codeql.yml'][0].conclusion = null
	await dispatch()
	assert.equal(dispatches.length, 0)

	runs['codeql.yml'][0].conclusion = 'success'
	runs['documentation.yml'][0].conclusion = 'failure'
	await dispatch()
	assert.equal(dispatches.length, 0)

	runs['documentation.yml'][0].conclusion = 'success'
	await promote()
	await dispatch()
	assert.equal(dispatches.length, 0)
})

test('lightweight release tags are rejected even without a candidate', async () => {
	const { refs, releases, promote } = repository()
	refs.set('tags/v0.4.0', commit)
	await assert.rejects(promote({ fromTag: true }), { message: 'v0.4.0 must be an annotated tag' })
	await assert.rejects(promote(), { message: 'v0.4.0 must be an annotated tag' })
	assert.equal(releases.length, 1)
})

for (const [reason, change, expected] of [
	['prerelease draft', draft => { draft.prerelease = true }, 'prerelease'],
	['published release', draft => { draft.draft = false }, 'published'],
	['different target', draft => { draft.target_commitish = previous }, 'different commit'],
	['conflicting asset', draft => draft.assets.push({ name: 'SHA256SUMS', digest: 'sha256:bad' }), 'differs']
]) {
	test('promotion stops before any writes on a ' + reason, async () => {
		const { refs, releases, prepare, mergeCandidate, promote } = repository()
		await prepare()
		mergeCandidate()
		const draft = { tag_name: 'v0.4.0', target_commitish: merge, draft: true, assets: [] }
		change(draft)
		releases.push(draft)
		const before = structuredClone(draft)
		await assert.rejects(promote(), error => error.message.includes(expected))
		assert.deepEqual(draft, before)
		assert.ok(!refs.has('tags/v0.4.0'))
	})
}

test('failed notes and uploads leave the public tag untouched and the draft resumable', async () => {
	const { refs, releases, repos, prepare, mergeCandidate, promote } = repository()
	await prepare()
	mergeCandidate()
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

test('a corrupt upload or a moved release branch stops tagging', async () => {
	const { refs, repos, prepare, mergeCandidate, promote } = repository()
	await prepare()
	mergeCandidate()
	const { uploadReleaseAsset } = repos
	repos.uploadReleaseAsset = async () => ({ data: { state: 'uploaded', digest: 'sha256:bad' } })
	await assert.rejects(promote(), error => error.message.includes('verify uploaded asset'))
	assert.ok(!refs.has('tags/v0.4.0'))

	repos.uploadReleaseAsset = async asset => {
		refs.set('heads/' + base, fix)
		return uploadReleaseAsset(asset)
	}
	await assert.rejects(promote(), error => error.message.includes('no longer matches'))
	assert.ok(!refs.has('tags/v0.4.0'))
})
