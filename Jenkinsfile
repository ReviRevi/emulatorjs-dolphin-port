// gc-core regression run, triggered by pushes (GitHub webhook) or run by hand.
//
// Every push, to any branch, runs scripts/regress.mjs on the pushed commit:
// each test DOL in test-content/expected.json with AOT off and on, in
// headless Chromium (SwiftShader), against the core committed in
// dist/data/cores. The cases are split over SHARDS pods that run in
// parallel; results show as JUnit tests on the build, and a failing case's
// screenshot is archived. Nothing is built from source here.
//
// Job setup: Pipeline script from SCM, this repo, branch main, script path
// Jenkinsfile. Run it once by hand so Jenkins registers the webhook trigger.
// Webhook (this repo, push events, application/json): the same URL as the
// website's and arcade-service's (each job only takes its own repo's pushes):
//   https://jaredlytle.dev/jenkins/generic-webhook-trigger/invoke?token=<token>
// Credentials (the website job's):
//   website-webhook-token  secret text, the <token> above
//   github-token           username/password: ReviRevi + the fine-grained
//                          token (Contents read-only on this repo if private)
// Agents: workers labelled 'gc-test' — the Kubernetes cloud's GC-Test-Worker
// pod template (jenkins-workers, zot-pull), running the test worker image
// built from ci/test-worker (its entrypoint.sh starts the agent). One case at
// a time per pod; SHARDS pods in parallel.
// Plugins: Kubernetes, Generic Webhook Trigger, JUnit.

pipeline {
  agent none

  parameters {
    string(name: 'BRANCH', defaultValue: 'main', description: 'Branch to test (set by the webhook)')
    string(name: 'SHARDS', defaultValue: '4', description: 'Pods running in parallel (the cases are split between them)')
    string(name: 'JOBS', defaultValue: '1', description: 'Cases at a time in each pod (the pod template is sized for 1)')
    string(name: 'ONLY', defaultValue: '', description: 'Only these test DOLs (comma-separated names); empty: all')
    string(name: 'ENV_FLAGS', defaultValue: '', description: 'DOLPHIN_* switches for every case, e.g. DOLPHIN_WASM_JIT_HLE_SYSCALL=0 (space-separated)')
  }

  triggers {
    GenericTrigger(
      genericVariables: [
        [key: 'BRANCH', value: '$.ref', regexpFilter: '^refs/heads/'],
        [key: 'WH_REF', value: '$.ref'],
        [key: 'WH_REPO', value: '$.repository.name'],
        [key: 'WH_DELETED', value: '$.deleted'],
      ],
      genericHeaderVariables: [[key: 'X-GitHub-Event', regexpFilter: '']],
      tokenCredentialId: 'website-webhook-token',
      causeString: '$WH_REPO push to $WH_REF',
      printContributedVariables: true,
      // Branch pushes to this repo only (not pings, tags or branch deletions).
      regexpFilterText: '$WH_REPO $x_github_event $WH_DELETED $WH_REF',
      regexpFilterExpression: '(?i)^emulatorjs-dolphin-port push false refs/heads/.+$'
    )
  }

  environment {
    REPO_URL     = 'https://github.com/ReviRevi/emulatorjs-dolphin-port.git'
  }

  options {
    skipDefaultCheckout()
    quietPeriod(0)
    timestamps()
    buildDiscarder(logRotator(numToKeepStr: '100'))
    timeout(time: 60, unit: 'MINUTES')
  }

  stages {
    stage('Prepare') {
      agent { label 'gc-test' }
      steps {
        script {
          def branch = params.BRANCH.trim()
          if (!(branch ==~ /^[A-Za-z0-9._\/-]+$/)) error("Unexpected branch name: '${branch}'")
          if (!(params.SHARDS.trim() ==~ /^[1-9][0-9]?$/)) error("SHARDS: 1-99")
          if (!(params.JOBS.trim() ==~ /^[1-9]$/)) error("JOBS: 1-9")
          if (!(params.ONLY.trim() ==~ /^[A-Za-z0-9_,-]*$/)) error("ONLY: test names, comma-separated")
          def flags = params.ENV_FLAGS.trim() ? params.ENV_FLAGS.trim().split(/\s+/) as List : []
          for (f in flags) if (!(f ==~ /^DOLPHIN_[A-Z0-9_]+=-?[0-9]+$/)) error("ENV_FLAGS: '${f}' isn't DOLPHIN_NAME=number")
          env.BRANCH_RESOLVED = branch
          env.REGRESS_ARGS = (params.ONLY.trim() ? "--only ${params.ONLY.trim()} " : '') +
                             flags.collect { "--env ${it}" }.join(' ')
        }
        // Shallow: the repo's history holds every built core.
        checkout([$class: 'GitSCM',
                  branches: [[name: "refs/heads/${env.BRANCH_RESOLVED}"]],
                  extensions: [[$class: 'CloneOption', shallow: true, depth: 1, noTags: true]],
                  userRemoteConfigs: [[url: env.REPO_URL, credentialsId: 'github-token',
                                       refspec: "+refs/heads/${env.BRANCH_RESOLVED}:refs/remotes/origin/${env.BRANCH_RESOLVED}"]]])
        script {
          env.GIT_SHA = sh(returnStdout: true, script: 'git rev-parse HEAD').trim()
          env.HAS_SUITE = (fileExists('scripts/regress.mjs') && fileExists('test-content/expected.json')).toString()
          def subject = sh(returnStdout: true, script: 'git log -1 --format=%s').trim()
          currentBuild.displayName = "#${env.BUILD_NUMBER} ${env.BRANCH_RESOLVED} @ ${env.GIT_SHA.substring(0, 7)}"
          currentBuild.description = subject.length() > 100 ? subject.substring(0, 100) + '…' : subject
          if (env.HAS_SUITE != 'true') echo("No regression suite on ${env.BRANCH_RESOLVED} @ ${env.GIT_SHA}: nothing to run.")
        }
      }
    }

    stage('Regression') {
      when {
        beforeAgent true
        expression { env.HAS_SUITE == 'true' }
      }
      steps {
        script {
          def n = params.SHARDS.trim() as Integer
          def jobs = params.JOBS.trim()
          def shards = [:]
          for (int i = 0; i < n; i++) {
            def idx = i
            shards["shard ${idx + 1}/${n}"] = {
              node('gc-test') {
                  // The pushed commit (fetched by branch, shallow; a newer push
                  // in between gets its own build).
                  checkout([$class: 'GitSCM',
                            branches: [[name: "refs/heads/${env.BRANCH_RESOLVED}"]],
                            extensions: [[$class: 'CloneOption', shallow: true, depth: 1, noTags: true]],
                            userRemoteConfigs: [[url: env.REPO_URL, credentialsId: 'github-token',
                                                 refspec: "+refs/heads/${env.BRANCH_RESOLVED}:refs/remotes/origin/${env.BRANCH_RESOLVED}"]]])
                  def head = sh(returnStdout: true, script: 'git rev-parse HEAD').trim()
                  if (head != env.GIT_SHA) echo("Note: ${env.BRANCH_RESOLVED} moved to ${head} since this build started; testing that.")
                  def rc = sh(returnStatus: true, script: """
                    set -e
                    ln -sfn /opt/gc-test/node_modules scripts/node_modules
                    node scripts/regress.mjs --shard ${idx}/${n} --jobs ${jobs} \
                      --junit results-${idx}.xml --shots shots-${idx} ${env.REGRESS_ARGS}
                  """)
                  junit(testResults: "results-${idx}.xml", allowEmptyResults: true)
                  archiveArtifacts(artifacts: "shots-${idx}/**", allowEmptyArchive: true)
                  if (rc != 0 && !fileExists("results-${idx}.xml")) error("Shard ${idx + 1}/${n} didn't finish (exit ${rc})")
              }
            }
          }
          parallel shards
        }
      }
    }
  }
}
