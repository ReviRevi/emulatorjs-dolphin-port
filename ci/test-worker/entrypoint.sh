#!/bin/sh

wget ${JENKINS_URL}/jnlpJars/agent.jar
java -jar agent.jar -name ${JENKINS_AGENT_NAME} -url ${JENKINS_URL} -secret ${JENKINS_SECRET}
