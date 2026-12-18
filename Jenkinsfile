// gc-core regression run, triggered by pushes (GitHub webhook) or run by hand.
//
// Every push, to any branch, runs scripts/regress.mjs on the pushed commit:
// each test DOL in test-content/expected.json with AOT off and on, in
// headless Chromium (SwiftShader), against the core committed in
// dist/data/cores. The cases are split over SHARDS pods that run in
// parallel; results show as JUnit tests on the build, and a failing case's
// screenshot is archived. Nothing is built from source here.
//
// Alongside it, the Benchmark stage (BENCHMARK, on by default) times the
// benchmark DOLs in test-content/bench.json with scripts/benchmark.mjs:
// emulated speed with the frame limiter off, this commit's core against
// main's (on main: against the commit before; with ENV_FLAGS: this same core
// with and without the switches, an A/B of them). Runs alternate between the
// two cores on the same pod, BENCH_REPS times each, split over BENCH_SHARDS
// pods. A case more than 5% slower (every run, not just the median) turns
// the stage yellow; it doesn't fail the build or hold the website back. The
// speeds go on the build's description; each pod's numbers are archived
// (bench-<k>.json).
//
// When every case passes (a full run: no ONLY or ENV_FLAGS), it starts the
// website build with this core: Build-and-Deploy-Website with
// WEBSITE_BRANCH=<branch> if the website has that branch, else master with
// GC_CORE_REF=<branch> and IMAGE_TAG=<branch> (main: the usual
// website:master), deployed (DEPLOY on: the live site gets this core)
// unless DEPLOY_WEBSITE is unticked; untick BUILD_WEBSITE to skip it.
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
    booleanParam(name: 'BENCHMARK', defaultValue: true, description: 'Time the benchmark DOLs (test-content/bench.json) against main\'s core (with ENV_FLAGS: this core with and without them)')
    string(name: 'BENCH_SHARDS', defaultValue: '4', description: 'Pods for the benchmark (beside the regression pods)')
    string(name: 'BENCH_REPS', defaultValue: '5', description: 'Timed runs per core per benchmark')
    booleanParam(name: 'BUILD_WEBSITE', defaultValue: true, description: 'When every case passes (full runs only), build the website with this core (deployed unless DEPLOY_WEBSITE is unticked)')
    booleanParam(name: 'DEPLOY_WEBSITE', defaultValue: true, description: 'Deploy that website build (the live site gets this core)')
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
    WEBSITE_REPO = 'https://github.com/ReviRevi/Website.git'
    WEBSITE_JOB  = 'Build-and-Deploy-Website'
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
          // New parameters are null in the first build after they're added: their defaults.
          if (!((params.BENCH_SHARDS ?: '4').trim() ==~ /^[1-9]$/)) error("BENCH_SHARDS: 1-9")
          if (!((params.BENCH_REPS ?: '5').trim() ==~ /^[1-9]$/)) error("BENCH_REPS: 1-9")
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
          env.HAS_BENCH = (fileExists('scripts/benchmark.mjs') && fileExists('test-content/bench.json')).toString()
          def subject = sh(returnStdout: true, script: 'git log -1 --format=%s').trim()
          currentBuild.displayName = "#${env.BUILD_NUMBER} ${env.BRANCH_RESOLVED} @ ${env.GIT_SHA.substring(0, 7)}"
          currentBuild.description = subject.length() > 100 ? subject.substring(0, 100) + '…' : subject
          if (env.HAS_SUITE != 'true') echo("No regression suite on ${env.BRANCH_RESOLVED} @ ${env.GIT_SHA}: nothing to run.")
        }
        // Whether the website has this branch too (for the website build after the tests).
        withCredentials([gitUsernamePassword(credentialsId: 'github-token')]) {
          script {
            env.WEBSITE_HAS_BRANCH = (sh(returnStatus: true, script:
              "git ls-remote --exit-code --heads '${env.WEBSITE_REPO}' 'refs/heads/${env.BRANCH_RESOLVED}' >/dev/null") == 0).toString()
          }
        }
      }
    }

    stage('Tests') {
      parallel {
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
                def k = i + 1  // shards counted from 1: names, --shard and file names alike
                shards["shard ${k}/${n}"] = {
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
                        node scripts/regress.mjs --shard ${k}/${n} --jobs ${jobs} \
                          --junit results-${k}.xml --shots shots-${k} ${env.REGRESS_ARGS}
                      """)
                      junit(testResults: "results-${k}.xml", allowEmptyResults: true)
                      archiveArtifacts(artifacts: "shots-${k}/**", allowEmptyArchive: true)
                      // Failed cases are in the JUnit results (the build turns UNSTABLE); a
                      // shard that couldn't report at all is marked too, the others go on.
                      if (rc != 0 && !fileExists("results-${k}.xml")) unstable("Shard ${k}/${n} didn't finish (exit ${rc}): see its log")
                  }
                }
              }
              parallel shards
            }
          }
        }

        stage('Benchmark') {
          when {
            beforeAgent true
            expression { env.HAS_BENCH == 'true' && params.BENCHMARK != false }
          }
          steps {
            script {
              def n = (params.BENCH_SHARDS ?: '4').trim() as Integer
              def reps = (params.BENCH_REPS ?: '5').trim()
              def flags = params.ENV_FLAGS.trim() ? params.ENV_FLAGS.trim().split(/\s+/) as List : []
              def only = params.ONLY.trim() ? "--only ${params.ONLY.trim()} " : ''
              def summaries = [:]
              def slow = []
              def shards = [:]
              for (int i = 0; i < n; i++) {
                def k = i + 1
                shards["bench ${k}/${n}"] = {
                  node('gc-test') {
                    checkout([$class: 'GitSCM',
                              branches: [[name: "refs/heads/${env.BRANCH_RESOLVED}"]],
                              extensions: [[$class: 'CloneOption', shallow: true, depth: 1, noTags: true]],
                              userRemoteConfigs: [[url: env.REPO_URL, credentialsId: 'github-token',
                                                   refspec: "+refs/heads/${env.BRANCH_RESOLVED}:refs/remotes/origin/${env.BRANCH_RESOLVED}"]]])
                    // The core to compare against: main's (on main, the commit
                    // before); with ENV_FLAGS, this same core without them.
                    def baseArg = ''
                    if (flags) baseArg = '--base dist'
                    else {
                      def ref
                      withCredentials([gitUsernamePassword(credentialsId: 'github-token')]) {
                        if (env.BRANCH_RESOLVED == 'main') {
                          sh 'git fetch --deepen=1 origin +refs/heads/main:refs/remotes/origin/main'
                          ref = 'HEAD~1'
                        } else {
                          sh 'git fetch --depth=1 --no-tags origin +refs/heads/main:refs/remotes/origin/main'
                          ref = 'origin/main'
                        }
                      }
                      def same = sh(returnStatus: true, script: "test \"\$(git rev-parse HEAD:dist)\" = \"\$(git rev-parse ${ref}:dist)\"") == 0
                      if (same) echo("The core is the same as ${ref}'s: timing it on its own.")
                      else {
                        sh "rm -rf base-core && mkdir base-core && git archive ${ref} dist | tar -x -C base-core"
                        baseArg = '--base base-core/dist'
                      }
                    }
                    def rc = sh(returnStatus: true, script: """
                      ln -sfn /opt/gc-test/node_modules scripts/node_modules
                      node scripts/benchmark.mjs --shard ${k}/${n} --reps ${reps} ${baseArg} ${only}\
                        ${flags.collect { "--env ${it}" }.join(' ')} --json bench-${k}.json --summary bench-${k}.txt
                    """)
                    archiveArtifacts(artifacts: "bench-${k}.json", allowEmptyArchive: true)
                    if (fileExists("bench-${k}.txt")) summaries[k] = readFile("bench-${k}.txt").trim()
                    if (rc != 0) slow << k
                  }
                }
              }
              parallel shards
              def lines = summaries.keySet().sort().collect { summaries[it] }.findAll { it }
              if (lines) {
                echo("Benchmark:\n" + lines.join('\n'))
                currentBuild.description = (currentBuild.description ?: '') + '\n' + lines.join('\n')
              }
              // Yellow stage, green build: a slower benchmark is a warning, not a gate.
              if (slow) catchError(buildResult: 'SUCCESS', stageResult: 'UNSTABLE') {
                error("Slower than the base core, or didn't run, in pod(s) ${slow.join(', ')}: see their logs")
              }
            }
          }
        }
      }
    }

    stage('Website') {
      when {
        expression {
          env.HAS_SUITE == 'true' && params.BUILD_WEBSITE && !params.ONLY.trim() && !params.ENV_FLAGS.trim() &&
            currentBuild.currentResult == 'SUCCESS'
        }
      }
      steps {
        script {
          def b = env.BRANCH_RESOLVED
          def m
          if (b in ['main', 'master']) {
            m = [WEBSITE_BRANCH: 'master']
          } else if (env.WEBSITE_HAS_BRANCH == 'true') {
            m = [WEBSITE_BRANCH: b]
          } else {
            def tag = b.replaceAll('[^A-Za-z0-9_.-]', '-').replaceAll('^[.-]+', '')
            if (tag.length() > 128) tag = tag.substring(0, 128)
            m = [WEBSITE_BRANCH: 'master', GC_CORE_REF: b, IMAGE_TAG: tag]
          }
          // A new parameter is null in the first build after it's added: on, as its default.
          def deploy = params.DEPLOY_WEBSITE != false
          echo("All passed: starting ${env.WEBSITE_JOB} with ${m} (DEPLOY ${deploy ? 'on' : 'off'})")
          def p = [string(name: 'WEBSITE_BRANCH', value: m.WEBSITE_BRANCH)]
          if (m.GC_CORE_REF) p += [string(name: 'GC_CORE_REF', value: m.GC_CORE_REF)]
          if (m.IMAGE_TAG) p += [string(name: 'IMAGE_TAG', value: m.IMAGE_TAG)]
          p += [booleanParam(name: 'DEPLOY', value: deploy)]
          build(job: env.WEBSITE_JOB, parameters: p, wait: false)
        }
      }
    }
  }
}
