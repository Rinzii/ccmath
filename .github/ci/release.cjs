const { createHash } = require('node:crypto')

function decimal(value) {
	return Number.isSafeInteger(Number(value)) && Number(value) >= 0 && String(Number(value)) === value
}

function releaseBranch(version) {
	const [major, minor] = version.split('.')
	return `release/${major}.${minor}.x`
}

function previousRelease(tags, releases, version) {
	const published = new Set(releases.filter(release => !release.draft && release.published_at)
		.map(release => release.tag_name))

	function order(name) {
		const parts = name.slice(1).split('.')
		if (!name.startsWith('v') || parts.length !== 3 || !parts.every(part => part.length <= 3 && decimal(part))) {
			return -1
		}

		return parts.reduce((value, part) => value * 1000 + Number(part), 0)
	}

	const target = order(`v${version}`)
	return tags.filter(tag => published.has(tag.name) && order(tag.name) >= 0 && order(tag.name) < target)
		.sort((a, b) => order(b.name) - order(a.name))[0]
}

async function reference(github, repo, ref) {
	try {
		return (await github.rest.git.getRef({ ...repo, ref })).data.object
	} catch (error) {
		if (error.status !== 404) throw error
	}
}

async function checkTag(github, repo, tag, commit) {
	const object = await reference(github, repo, `tags/${tag}`)
	if (object?.type !== 'tag') throw new Error(`${tag} must be an annotated tag`)

	const { data } = await github.rest.git.getTag({ ...repo, tag_sha: object.sha })
	if (data.tag !== tag || data.object.type !== 'commit' || data.object.sha !== commit) {
		throw new Error(`${tag} points to a different commit`)
	}
}

async function createTag(github, repo, tag, commit) {
	const { git } = github.rest
	const { data } = await git.createTag({ ...repo, tag, message: `CCMath ${tag}`, object: commit, type: 'commit' })
	await git.createRef({ ...repo, ref: `refs/tags/${tag}`, sha: data.sha })
}

async function comparison(github, repo, base, head) {
	const { data } = await github.rest.repos.compareCommitsWithBasehead({ ...repo, basehead: `${base}...${head}` })
	return data
}

async function needsMainMerge(github, repo, main, candidate) {
	const { status, files } = await comparison(github, repo, main, candidate)
	if (status === 'identical' || status === 'behind') return false

	const comparisonFileLimit = 300
	if (!files?.length || files.length >= comparisonFileLimit) return true

	const isCI = path => path.startsWith('.github/workflows/') || path.startsWith('.github/ci/')
	return files.some(file => !isCI(file.filename) || (file.previous_filename && !isCI(file.previous_filename)))
}

function advancesRelease({ status, base_commit: base, merge_base_commit: ancestor }) {
	if (status === 'ahead') return true

	return status === 'diverged' && base.parents.length === 2 && base.parents[1].sha === ancestor.sha
		&& base.commit.tree.sha === ancestor.commit.tree.sha
}

function candidateBranch(version, number) {
	if (!decimal(number) || number === '0') throw new Error('Use a positive candidate number')

	return `candidate/${version}-RC${number}`
}

async function prepareCandidate({ github, repo, version, number, branch, commit, createRefs }) {
	const series = releaseBranch(version)
	const source = candidateBranch(version, number)
	if (branch !== 'main' && branch !== source) throw new Error(`Run from main or ${source}`)

	const { repos, git } = github.rest
	const pages = { ...repo, per_page: 100 }
	const tags = await github.paginate(repos.listTags, pages)
	const releases = await github.paginate(repos.listReleases, pages)
	const target = `v${version}`
	if (tags.some(tag => tag.name === target) || releases.some(release => release.tag_name === target)) {
		throw new Error(`${target} already has a tag or release`)
	}

	const previous = previousRelease(tags, releases, version)
	if (!previous || !advancesRelease(await comparison(github, repo, previous.commit.sha, commit))) {
		throw new Error(`${target} must advance the previous published release`)
	}

	const release = await reference(github, repo, `heads/${series}`)
	const head = await reference(github, repo, `heads/${source}`)
	const main = await reference(github, repo, 'heads/main')
	if (release && release.sha !== previous.commit.sha) throw new Error(`${series} has moved from ${previous.name}`)

	if (!main || (branch === 'main' ? main : head)?.sha !== commit) {
		throw new Error(`${branch} changed during the build`)
	}

	if (head && head.sha !== commit) throw new Error(`Run from ${source} to keep its existing changes`)

	const project = `${process.env.GITHUB_SERVER_URL || 'https://github.com'}/${repo.owner}/${repo.repo}`
	const summary = [
		`## ${createRefs ? 'Prepared' : 'Preview of'} CCMath ${version} RC${number}`,
		`[${series}](${project}/tree/${previous.commit.sha}) at ${previous.commit.sha}`,
		`[${source}](${project}/tree/${commit}) at ${commit}`,
		`[Review the changes since ${previous.name}](${project}/compare/${previous.commit.sha}...${commit})`
	]
	const setup = `Have an administrator create ${series} at ${previous.commit.sha}. Run again from ${branch} with Create branches enabled.`
	if (!createRefs) {
		if (!release) {
			const { data: rules } = await github.request('GET /repos/{owner}/{repo}/rules/branches/{branch}', { ...repo, branch: series })
			if (rules.some(rule => rule.type === 'creation')) return [...summary, setup].join('\n\n')
		}

		return [...summary, 'Run again with Create branches enabled to start review.'].join('\n\n')
	}

	const mergeIntoMain = await needsMainMerge(github, repo, main.sha, commit)

	if (!release) {
		try {
			await git.createRef({ ...repo, ref: `refs/heads/${series}`, sha: previous.commit.sha })
		} catch (error) {
			if (error.status !== 403 && error.status !== 422) throw error

			throw new Error(`${error.message}. ${setup}`)
		}
	}

	if (!head) await git.createRef({ ...repo, ref: `refs/heads/${source}`, sha: commit })

	const pulls = await github.paginate(github.rest.pulls.list, {
		...pages, state: 'open', head: `${repo.owner}:${source}`
	})

	function pullRequest(destination, title) {
		const open = pulls.find(pull => pull.base.ref === destination && pull.head.repo?.full_name === `${repo.owner}/${repo.repo}`)
		if (open) return `[${title}](${open.html_url})`

		const query = new URLSearchParams({ quick_pull: '1', title, body: '' })
		return `[Prepare PR for ${title}](${project}/compare/${destination}...${source}?${query})`
	}

	if (mergeIntoMain) {
		summary.push(pullRequest('main', `Merge ${source} into main`), 'Merge the fixes into main with a merge commit first.')
	}

	summary.push(
		pullRequest(series, `CCMath ${version} Release Candidate`),
		`After review, merge ${source} into ${series} with a merge commit.`,
		'Once CI, CodeQL and documentation pass, the release workflow tags the merge and prepares a draft for publication.'
	)
	return summary.join('\n\n')
}

async function mergedCandidate(github, repo, branch, commit) {
	const requests = await github.paginate(github.rest.pulls.list, { ...repo, state: 'closed', base: branch, per_page: 100 })
	const pull = requests.find(pull => pull.merged_at && pull.merge_commit_sha === commit
		&& pull.head.repo?.full_name === `${repo.owner}/${repo.repo}` && pull.head.ref.startsWith('candidate/'))
	if (!pull) return

	const [version, number] = pull.head.ref.slice('candidate/'.length).split('-RC')
	const parts = version.split('.')
	if (parts.length !== 3 || !parts.every(decimal) || candidateBranch(version, number) !== pull.head.ref || releaseBranch(version) !== branch) {
		throw new Error(`Invalid release candidate ${pull.head.ref} for ${branch}`)
	}

	return { version, ref: pull.head.ref, sha: pull.head.sha, number: pull.number }
}

async function pendingCheck(github, repo, branch, commit) {
	for (const workflow of ['ci.yml', 'codeql.yml', 'documentation.yml']) {
		const runs = await github.paginate(github.rest.actions.listWorkflowRuns, {
			...repo, per_page: 100, workflow_id: workflow, branch, head_sha: commit
		})
		const latest = runs.find(run => run.event === 'push')
		if (latest?.conclusion !== 'success') return { workflow, conclusion: latest?.conclusion }
	}
}

async function dispatchRelease({ github, repo, branch, commit }) {
	const release = await reference(github, repo, `heads/${branch}`)
	if (release?.sha !== commit) return

	const pending = await pendingCheck(github, repo, branch, commit)
	if (pending) return pending

	const candidate = await mergedCandidate(github, repo, branch, commit)
	if (!candidate || await reference(github, repo, `tags/v${candidate.version}`)) return

	await github.rest.actions.createWorkflowDispatch({
		...repo, workflow_id: 'prepare-release.yml', ref: branch, inputs: { version: `v${candidate.version}`, merge_sha: commit }
	})
}

async function checkApproval(github, repo, candidate) {
	const { repos, pulls } = github.rest
	const pages = { ...repo, per_page: 100, pull_number: candidate.number }
	const decisions = new Map()
	for (const entry of await github.paginate(pulls.listReviews, pages)) {
		if (entry.user && ['APPROVED', 'CHANGES_REQUESTED', 'DISMISSED'].includes(entry.state)) {
			decisions.set(entry.user.login, entry)
		}
	}

	let approved = false
	for (const [username, entry] of decisions) {
		if (entry.state === 'DISMISSED') continue

		const { data } = await repos.getCollaboratorPermissionLevel({ ...repo, username })
		if (data.permission !== 'write' && data.permission !== 'admin') continue

		if (entry.state === 'CHANGES_REQUESTED') {
			throw new Error(`Resolve change requests before approval of ${candidate.ref} on #${candidate.number}`)
		}

		if (entry.commit_id === candidate.sha) approved = true
	}

	if (!approved) throw new Error(`Missing approval of ${candidate.ref} on #${candidate.number} from a reviewer with write access`)
}

async function checkPromotion(github, repo, version, commit, previous) {
	if (!previous) throw new Error('Missing the previous published release')

	const series = releaseBranch(version)
	const release = await reference(github, repo, `heads/${series}`)
	if (release?.sha !== commit) throw new Error(`${series} no longer matches the release merge`)

	const candidate = await mergedCandidate(github, repo, series, commit)
	if (candidate?.version !== version) throw new Error(`Missing the merged candidate PR for ${version} into ${series}`)

	const { ref: source, sha: head } = candidate
	const { git } = github.rest
	const { data: merge } = await git.getCommit({ ...repo, commit_sha: commit })
	if (merge.parents.length !== 2 || merge.parents[0].sha !== previous.commit.sha || merge.parents[1].sha !== head) {
		throw new Error(`Expected ${previous.name} and ${source} as the merge parents`)
	}

	const { data: reviewed } = await git.getCommit({ ...repo, commit_sha: head })
	if (merge.tree.sha !== reviewed.tree.sha) throw new Error('The merge tree differs from the reviewed candidate')

	const main = await reference(github, repo, 'heads/main')
	if (!main || await needsMainMerge(github, repo, main.sha, head)) {
		throw new Error(`Merge ${source} into main before releasing`)
	}

	const pending = await pendingCheck(github, repo, series, commit)
	if (pending) throw new Error(`Run ${pending.workflow} successfully on ${series} at ${commit} before promotion`)

	await checkApproval(github, repo, candidate)
	return candidate
}

async function attachAssets(repos, repo, release, assets) {
	const pending = []
	for (const [name, bytes] of assets) {
		const digest = 'sha256:' + createHash('sha256').update(bytes).digest('hex')
		const existing = release.assets.find(asset => asset.name === name)
		if (!existing || (existing.state === 'starter' && existing.size === 0)) {
			pending.push({ name, bytes, digest, starter: existing?.id })
		} else if (existing.state !== 'uploaded' || existing.digest !== digest) {
			throw new Error(`Draft asset ${name} differs from this build`)
		}
	}

	for (const { name, bytes, digest, starter } of pending) {
		if (starter) await repos.deleteReleaseAsset({ ...repo, asset_id: starter })

		const { data } = await repos.uploadReleaseAsset({ ...repo, release_id: release.id, name, data: bytes })
		if (data.state !== 'uploaded' || data.digest !== digest) throw new Error(`Could not verify uploaded asset ${name}`)
	}
}

async function prepareStable({ github, repo, version, branch, commit, fromTag, assets, groupChanges }) {
	const { repos } = github.rest
	const pages = { ...repo, per_page: 100 }
	const tags = await github.paginate(repos.listTags, pages)
	const releases = await github.paginate(repos.listReleases, pages)
	const tag = `v${version}`
	const tagged = fromTag || tags.some(entry => entry.name === tag)
	if (tagged) await checkTag(github, repo, tag, commit)

	let release = releases.find(entry => entry.tag_name === tag)
	if (release) {
		if (!release.draft) throw new Error(`${tag} already has a published release`)

		if (release.prerelease) throw new Error(`${tag} has a prerelease draft`)

		const target = release.target_commitish.toLowerCase()
		const pinned = target.length === commit.length && [...target].every(c => '0123456789abcdef'.includes(c))
		if ((!tagged || pinned) && target !== commit) throw new Error(`Draft for ${tag} targets a different commit`)
	}

	const previous = previousRelease(tags, releases, version)
	const series = releaseBranch(version)
	if (!fromTag && branch !== series) throw new Error(`Promote the candidate from ${series}`)

	const head = await checkPromotion(github, repo, version, commit, previous)

	if (!release) {
		const target = { ...repo, tag_name: tag, target_commitish: commit }
		const { data: notes } = await repos.generateReleaseNotes({ ...target, previous_tag_name: previous.name })
		release = (await repos.createRelease({
			...target,
			name: `CCMath ${tag}`,
			body: groupChanges(notes.body),
			draft: true,
			prerelease: false
		})).data
	}

	await attachAssets(repos, repo, release, assets)

	if (!tagged) {
		await checkPromotion(github, repo, version, commit, previous)
		await createTag(github, repo, tag, commit)
	}

	await checkTag(github, repo, tag, commit)
	return { release, head }
}

module.exports = { prepareCandidate, dispatchRelease, prepareStable }
