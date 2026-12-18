# Test worker for gc-core's regression run (scripts/regress.mjs): a Jenkins
# agent (entrypoint.sh, as the other workers) with headless Chromium and
# SwiftShader (no GPU needed) through Playwright, and pngjs to read the
# checksum rows off screenshots. Jenkins runs it as the jnlp container of
# its GC-Test-Worker pod template (label gc-test), so it is the agent itself.
#
# Build and push:
#   podman build -t registry.jaredlytle.dev/gc-test-worker:1.0 .
#   podman push registry.jaredlytle.dev/gc-test-worker:1.0
#
# The playwright npm package must be the same version as the image's
# browsers: change both through PLAYWRIGHT_VERSION.
ARG PLAYWRIGHT_VERSION=1.65.2
FROM mcr.microsoft.com/playwright:v${PLAYWRIGHT_VERSION}-noble
ARG PLAYWRIGHT_VERSION

# The agent (Java, wget for agent.jar) and git for the checkout.
RUN apt-get update \
 && apt-get install -y --no-install-recommends openjdk-21-jre-headless wget git ca-certificates \
 && rm -rf /var/lib/apt/lists/*

# The runner's packages, at a fixed place: the pipeline links
# scripts/node_modules here (ES modules don't look at NODE_PATH).
WORKDIR /opt/gc-test
RUN npm init -y >/dev/null \
 && npm install --no-audit --no-fund --save-exact "playwright@${PLAYWRIGHT_VERSION}" pngjs@7.0.0 \
 && npm cache clean --force \
 && node -e "require('playwright'); require('pngjs'); console.log('ok')"

# Browsers come with the image (PLAYWRIGHT_BROWSERS_PATH=/ms-playwright).
ENV NODE_ENV=production
COPY entrypoint.sh /usr/local/bin/entrypoint.sh
RUN chmod 755 /usr/local/bin/entrypoint.sh
WORKDIR /home/jenkins/agent
ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
