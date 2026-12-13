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

function latestCandidate(tags, version) {
	const prefix = `v${version}-rc.`
	const number = tag => tag.name.slice(prefix.length)

	return tags.filter(tag => tag.name.startsWith(prefix) && decimal(number(tag)) && Number(number(tag)) > 0)
		.sort((a, b) => Number(number(b)) - Number(number(a)))[0]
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
	return data.status
}

async function prepareCandidate({ github, repo, version, number, branch, commit, createRefs }) {
	const series = releaseBranch(version)
	if (branch !== 'main' && branch !== series) throw new Error(`Run from main or ${series}`)

	if (!decimal(number) || number === '0') throw new Error('Use a positive candidate number')

	const { repos, git } = github.rest
	const pages = { ...repo, per_page: 100 }
	const tags = await github.paginate(repos.listTags, pages)
	const releases = await github.paginate(repos.listReleases, pages)
	const target = `v${version}`
	if (tags.some(tag => tag.name === target) || releases.some(release => release.tag_name === target)) {
		throw new Error(`${target} already has a tag or release`)
	}

	const previous = previousRelease(tags, releases, version)
	if (!previous || await comparison(github, repo, previous.commit.sha, commit) !== 'ahead') {
		throw new Error(`${target} must advance the previous published release`)
	}

	const base = `review-base/${previous.name}`
	const frozen = await reference(github, repo, `heads/${base}`)
	const release = await reference(github, repo, `heads/${series}`)
	const main = await reference(github, repo, 'heads/main')
	if (frozen && frozen.sha !== previous.commit.sha) throw new Error(`${base} has moved from ${previous.name}`)

	if (!main || (branch === 'main' ? main : release)?.sha !== commit) {
		throw new Error(`${branch} changed during the build`)
	}

	if (release && release.sha !== commit) throw new Error(`Run from ${series} to keep its existing changes`)

	const candidate = `${target}-rc.${number}`
	const latest = latestCandidate(tags, version)
	const existing = latest?.name === candidate
	if (existing) {
		await checkTag(github, repo, candidate, commit)
	} else if (latest) {
		if (Number(latest.name.split('.').at(-1)) > Number(number)) throw new Error(`${latest.name} is newer`)

		if (await comparison(github, repo, latest.commit.sha, commit) !== 'ahead') {
			throw new Error(`The new candidate must advance ${latest.name}`)
		}
	}

	const project = `${process.env.GITHUB_SERVER_URL || 'https://github.com'}/${repo.owner}/${repo.repo}`
	const summary = [
		`## ${createRefs ? 'Prepared' : 'Preview of'} CCMath ${candidate}`,
		`[${base}](${project}/tree/${previous.commit.sha}) at ${previous.commit.sha}`,
		`[${series}](${project}/tree/${commit}) at ${commit}`,
		`[Review the changes since ${previous.name}](${project}/compare/${previous.commit.sha}...${commit})`
	]
	const setup = `Have an administrator create ${series} at ${commit}. Run again from ${series} with Create branches and tag enabled.`
	if (!createRefs) {
		if (!release) {
			const { data: rules } = await github.request('GET /repos/{owner}/{repo}/rules/branches/{branch}', { ...repo, branch: series })
			if (rules.some(rule => rule.type === 'creation')) return [...summary, setup].join('\n\n')
		}

		return [...summary, 'Run again with Create branches and tag enabled to start review.'].join('\n\n')
	}

	const status = await comparison(github, repo, commit, main.sha)
	if (!release) {
		try {
			await git.createRef({ ...repo, ref: `refs/heads/${series}`, sha: commit })
		} catch (error) {
			if (error.status !== 403 && error.status !== 422) throw error

			throw new Error(`${error.message}. ${setup}`)
		}
	}

	if (!frozen) await git.createRef({ ...repo, ref: `refs/heads/${base}`, sha: previous.commit.sha })

	if (!existing) await createTag(github, repo, candidate, commit)

	const pulls = await github.paginate(github.rest.pulls.list, {
		...pages, state: 'open', head: `${repo.owner}:${series}`
	})

	function pullRequest(destination, title, body) {
		const open = pulls.find(pull => pull.base.ref === destination && pull.head.repo?.full_name === `${repo.owner}/${repo.repo}`)
		if (open) return `[${title}](${open.html_url})`

		const query = new URLSearchParams({ quick_pull: '1', title, body })
		return `[Prepare PR for ${title}](${project}/compare/${destination}...${series}?${query})`
	}

	summary.push(pullRequest(base, `CCMath ${version} Release Candidate`, [
		`This is the review PR for ${target}. It covers the changes since ${previous.name}. Please close it without merging once the release is published.`,
		`Please flag any issues with numerical results, the public API, or compiler support that should block this release. Target fixes at ${series} and record your approval here on the latest candidate.`
	].join('\n\n')))

	if (status === 'behind' || status === 'diverged') {
		summary.push(pullRequest('main', `Merge ${series} into main`,
			`Please wait for approval on the ${target} release candidate before merging this PR.`))
	}

	summary.push(
		`Check [CI](${project}/actions/workflows/ci.yml) and [CodeQL](${project}/actions/workflows/codeql.yml) on ${series}. Run either workflow manually if missing for this commit.`,
		'After approval, merge outstanding fixes into main with a merge commit.',
		`Run [Prepare release](${project}/actions/workflows/prepare-release.yml) from ${series} for ${target} with promotion enabled.`,
		`After publishing, close the review PR without merging it and remove only ${base}.`
	)
	return summary.join('\n\n')
}

async function checkPromotion(github, repo, version, commit, candidate, previous) {
	const { repos, pulls, actions } = github.rest
	const pages = { ...repo, per_page: 100 }
	const series = releaseBranch(version)

	await checkTag(github, repo, candidate.name, commit)

	const release = await reference(github, repo, `heads/${series}`)
	if (release?.sha !== commit) throw new Error(`${series} no longer matches ${candidate.name}`)

	const main = await reference(github, repo, 'heads/main')
	if (!main || !['ahead', 'identical'].includes(await comparison(github, repo, commit, main.sha))) {
		throw new Error(`Merge ${series} into main before releasing`)
	}

	if (!previous) throw new Error('Missing the previous published release')

	for (const workflow of ['ci.yml', 'codeql.yml']) {
		const runs = await github.paginate(actions.listWorkflowRuns, {
			...pages, workflow_id: workflow, branch: series, head_sha: commit
		})
		const latest = runs.find(run => run.event === 'push' || run.event === 'workflow_dispatch')
		if (latest?.conclusion !== 'success') throw new Error(`Run ${workflow} successfully on ${series} at ${commit} before promotion`)
	}

	const requests = await github.paginate(pulls.list, {
		...pages, state: 'open', head: `${repo.owner}:${series}`, base: `review-base/${previous.name}`
	})
	const review = requests.find(pull => !pull.draft && pull.head.repo?.full_name === `${repo.owner}/${repo.repo}`
		&& pull.head.sha === commit && pull.base.sha === previous.commit.sha)
	if (!review) throw new Error(`Missing the review PR for ${candidate.name}`)

	const decisions = new Map()
	for (const entry of await github.paginate(pulls.listReviews, { ...pages, pull_number: review.number })) {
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
			throw new Error(`Resolve change requests before approval of ${candidate.name} on #${review.number}`)
		}

		if (entry.commit_id === commit) approved = true
	}

	if (!approved) throw new Error(`Obtain approval for ${candidate.name} on #${review.number} from a reviewer with write access`)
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

async function prepareStable({ github, repo, version, branch, commit, fromTag, promote, assets, groupChanges }) {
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
	const candidate = latestCandidate(tags, version)
	if (candidate) {
		const series = releaseBranch(version)
		if (!fromTag && (!promote || branch !== series)) throw new Error(`Promote the candidate from ${series}`)

		await checkPromotion(github, repo, version, commit, candidate, previous)
	} else if (promote) {
		throw new Error(`No candidate exists for ${tag}`)
	}

	if (!release) {
		const target = { ...repo, tag_name: tag, target_commitish: commit }
		const { data: notes } = await repos.generateReleaseNotes({ ...target, previous_tag_name: previous?.name })
		release = (await repos.createRelease({
			...target,
			name: `CCMath ${tag}`,
			body: groupChanges(notes.body),
			draft: true,
			prerelease: false
		})).data
	}

	await attachAssets(repos, repo, release, assets)

	if (candidate && !tagged) {
		await checkPromotion(github, repo, version, commit, candidate, previous)
		await createTag(github, repo, tag, commit)
	}

	return release
}

module.exports = { prepareCandidate, prepareStable }
